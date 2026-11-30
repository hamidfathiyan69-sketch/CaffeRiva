"""Isolated tests: no network, apt, real home changes, or project installs."""
import json
import os
from pathlib import Path
import socket
import subprocess
import sys
import tempfile
import threading
import unittest
from unittest.mock import patch
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from core import (Workbench, Runner, OperationError, Cancelled, validate_project,
                  dependency_tree_matches, redact, desktop_entry, set_autostart)


class CoreTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.home = Path(self.temp.name)
        self.w = Workbench(home=self.home)

    def tearDown(self):
        self.w.stop_server()
        self.w.release()
        self.temp.cleanup()

    def test_valid_path(self):
        self.assertEqual(validate_project(self.home / 'Projects/CaffeRiva', self.home), self.w.project)

    def test_outside_path_rejected(self):
        with self.assertRaises(OperationError):
            validate_project(self.home / 'Other', self.home)

    def test_symlink_rejected(self):
        (self.home / 'Projects').symlink_to(self.home, target_is_directory=True)
        with self.assertRaises(OperationError):
            validate_project(self.home / 'Projects/CaffeRiva', self.home)

    def test_path_rechecked(self):
        (self.home / 'Projects').symlink_to(self.home, target_is_directory=True)
        with self.assertRaises(OperationError):
            self.w.dependencies()

    def test_single_instance(self):
        self.w.acquire()
        second = Workbench(home=self.home)
        with self.assertRaises(OperationError):
            second.acquire()
        self.w.release()
        second.acquire()
        second.release()

    def test_lock_symlink(self):
        (self.w.state / 'operation.lock').symlink_to(self.home / 'victim')
        with self.assertRaises(OperationError):
            self.w.acquire()

    def test_redaction(self):
        value = redact('https://user:password@github.com token=abcdef ghp_123456789012 Bearer abc.def')
        for secret in ('user:password', 'abcdef', 'ghp_123456789012', 'abc.def'):
            self.assertNotIn(secret, value)

    def test_runner_success(self):
        self.assertIn('hello', self.w.runner.run([sys.executable, '-c', 'print("hello")']))

    def test_runner_failure(self):
        with self.assertRaisesRegex(OperationError, '7'):
            self.w.runner.run([sys.executable, '-c', 'raise SystemExit(7)'])

    def test_timeout(self):
        with self.assertRaises(OperationError):
            self.w.runner.run([sys.executable, '-c', 'import time; time.sleep(30)'], timeout=.1)

    def test_cancel_running(self):
        timer = threading.Timer(.15, self.w.runner.cancel.set)
        timer.start()
        try:
            with self.assertRaises(Cancelled):
                self.w.runner.run([sys.executable, '-c', 'import time; time.sleep(30)'])
        finally:
            timer.join()

    def test_cancel_before_start(self):
        self.w.runner.cancel.set()
        with self.assertRaises(Cancelled):
            self.w.perform('prepare')
        self.assertEqual(json.loads(self.w.save_report().read_text())['status'], 'cancelled')

    def test_stop_on_first_failure(self):
        with patch.object(self.w, 'preflight', side_effect=OperationError('stop')), patch.object(self.w, 'system_tools') as tools:
            with self.assertRaises(OperationError):
                self.w.perform('prepare')
            tools.assert_not_called()
        self.assertEqual(len(self.w.results), 1)
        self.assertEqual(self.w.overall_status, 'failed')

    def test_five_stage_success_and_skip(self):
        with patch.object(self.w, 'preflight', return_value='ok'), patch.object(self.w, 'system_tools', return_value='SKIP: ready'), patch.object(self.w, 'node', return_value='ok'), patch.object(self.w, 'dependencies', return_value='ok'), patch.object(self.w, 'npm_action', return_value='ok'):
            self.w.perform('prepare')
        self.assertEqual(len(self.w.results), 5)
        self.assertEqual(self.w.results[1].status, 'skipped')
        self.assertEqual(self.w.overall_status, 'success')

    def test_report_private(self):
        report = self.w.save_report()
        self.assertEqual(report.stat().st_mode & 0o777, 0o600)
        self.assertEqual(self.w.state.stat().st_mode & 0o777, 0o700)

    def test_no_server_does_not_kill(self):
        with patch.object(Runner, 'terminate') as kill:
            self.w.stop_server()
            kill.assert_not_called()

    def test_unknown_action(self):
        with self.assertRaises(OperationError):
            self.w.perform('shell')

    def test_dependency_tree(self):
        lock = {'packages': {'': {}, 'node_modules/a': {'version': '1', 'integrity': 'abc'}, 'node_modules/optional': {'version': '2', 'optional': True}}}
        installed = {'packages': {'node_modules/a': {'version': '1', 'integrity': 'abc'}}}
        self.assertTrue(dependency_tree_matches(lock, installed))
        installed['packages']['node_modules/a']['version'] = '2'
        self.assertFalse(dependency_tree_matches(lock, installed))
        self.assertFalse(dependency_tree_matches(lock, {'packages': {}}))

    def test_autostart_opt_in(self):
        target = self.home / '.config/autostart/cafferiva-control-center.desktop'
        self.assertFalse(target.exists())
        set_autostart(self.home, self.home / 'panel', True)
        self.assertIn('Exec=/usr/bin/python3', target.read_text())
        set_autostart(self.home, self.home / 'panel', False)
        self.assertFalse(target.exists())

    def test_desktop_quote(self):
        value = desktop_entry('/tmp/a b%test')
        self.assertIn('"/tmp/a b%%test/app.py"', value)
        self.assertNotIn('sudo', value)

    def test_apt_is_not_interrupted(self):
        with patch('core.missing_packages', side_effect=[['git'], []]), patch('core.shutil.which', return_value='/usr/bin/pkexec'), patch.object(self.w.runner, 'run') as run:
            self.w.system_tools()
        self.assertEqual(run.call_count, 2)
        for call in run.call_args_list:
            self.assertFalse(call.kwargs['cancellable'])
            self.assertIsNone(call.kwargs['timeout'])

    def test_low_space(self):
        with patch('core.os.geteuid', return_value=1000), patch('core.shutil.disk_usage') as usage:
            usage.return_value.free = 1024
            with self.assertRaises(OperationError):
                self.w.preflight()


if __name__ == '__main__':
    unittest.main()
