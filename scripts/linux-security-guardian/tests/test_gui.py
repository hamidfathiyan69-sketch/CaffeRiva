"""Tk smoke tests; required under Xvfb in CI, optional without a local display."""
import os
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))


class GuiTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        try:
            import tkinter as tk
            root = tk.Tk()
            root.destroy()
        except Exception as error:
            if os.environ.get('REQUIRE_TK_TESTS'):
                raise
            raise unittest.SkipTest(str(error))

    def setUp(self):
        import tkinter as tk
        from app import App
        from guardian import Guardian
        self.temp = tempfile.TemporaryDirectory()
        self.root = tk.Tk()
        self.guardian = Guardian(Path(self.temp.name) / 'state')
        self.app = App(self.root, self.guardian)
        self.root.update()

    def tearDown(self):
        self.root.after_cancel(self.app.after_id)
        self.guardian.release()
        self.root.destroy()
        self.temp.cleanup()

    def test_persian_labels(self):
        from rtl import visual
        self.assertEqual(self.app.buttons[0].cget('text'), visual('بررسی امنیت سیستم'))
        self.assertTrue(self.app.cancel_button.instate(['disabled']))

    def test_render_unknown_not_safe(self):
        from rtl import visual
        report = {'kind': 'system', 'timestamp_utc': 'test', 'ports': [],
                  'findings': [{'check': 'UFW', 'status': 'unknown', 'evidence': 'permission denied', 'advice': 'بررسی کن'}]}
        self.app.render(report)
        text = self.app.overview.get('1.0', 'end')
        self.assertIn(visual('نامشخص'), text)
        self.assertIn('permission denied', text)

    def test_ports_populate_and_clear_on_file_report(self):
        self.app.render({'kind': 'system', 'timestamp_utc': 'test', 'findings': [],
                         'ports': [{'protocol': 'tcp', 'local': '127.0.0.1:5173', 'scope': 'loopback', 'process': 'node'}]})
        self.assertEqual(len(self.app.ports.get_children()), 1)
        self.app.render({'kind': 'baseline', 'timestamp_utc': 'test', 'root': '/tmp/test',
                         'coverage': {'file_count': 1, 'bytes_hashed': 5, 'skipped': []}})
        self.assertEqual(len(self.app.ports.get_children()), 0)

    def test_copy_uses_logical_unicode(self):
        import json
        self.app.last_report = {'evidence': 'سلام', 'kind': 'test'}
        with patch('app.DIALOGS.askyesno', return_value=True):
            self.app.copy_report()
        self.assertEqual(json.loads(self.root.clipboard_get()), self.app.last_report)

    def test_errors_invalidate_old_report(self):
        self.app.last_report = {'old': True}
        self.app.events.put(('error', (False, 'test failure')))
        self.root.after_cancel(self.app.after_id)
        with patch('app.DIALOGS.showwarning'):
            self.app.poll()
        self.assertIsNone(self.app.last_report)
        self.assertFalse(self.app.busy)

    def test_worker_does_not_run_command_from_ui_input(self):
        self.app.worker('not-supported')
        kind, value = self.app.events.get_nowait()
        self.assertEqual(kind, 'error')
        self.assertFalse(value[0])


if __name__ == '__main__':
    unittest.main()
