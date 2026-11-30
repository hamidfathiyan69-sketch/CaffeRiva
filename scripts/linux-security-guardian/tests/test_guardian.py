"""Offline, isolated tests. Never touches actual firewall/SSH configuration."""
import copy
import json
import os
from pathlib import Path
import sys
import tempfile
import threading
import unittest
from unittest.mock import patch
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import guardian as g


class FileTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.base = Path(self.temp.name)
        self.folder = self.base / 'target'
        self.folder.mkdir()
        (self.folder / 'a.txt').write_text('hello')
        self.guardian = g.Guardian(self.base / 'state')

    def tearDown(self):
        self.guardian.release()
        self.temp.cleanup()

    def test_hash_and_metadata(self):
        data = g.snapshot(self.folder)
        self.assertEqual(data['coverage']['file_count'], 1)
        self.assertEqual(data['files']['a.txt']['sha256'], '2cf24dba5fb0a30e26e83b2ac5b9e29e1b161e5c1fa7425e73043362938b9824')
        self.assertEqual(data['files']['a.txt']['size'], 5)
        self.assertNotIn('hello', json.dumps(data))

    def test_changes_and_unchanged_baseline(self):
        self.guardian.create_baseline(self.folder)
        original = self.guardian.baseline_path.read_bytes()
        (self.folder / 'a.txt').write_text('modified')
        (self.folder / 'b.txt').write_text('added')
        changes = self.guardian.compare_baseline()['changes']
        self.assertEqual(changes['content_changed'], ['a.txt'])
        self.assertEqual(changes['added'], ['b.txt'])
        self.assertEqual(self.guardian.baseline_path.read_bytes(), original)

    def test_deletion(self):
        self.guardian.create_baseline(self.folder)
        (self.folder / 'a.txt').unlink()
        self.assertEqual(self.guardian.compare_baseline()['changes']['removed'], ['a.txt'])

    def test_permissions(self):
        self.guardian.create_baseline(self.folder)
        (self.folder / 'a.txt').chmod(0o700)
        self.assertEqual(self.guardian.compare_baseline()['changes']['metadata_changed'], ['a.txt'])

    def test_unchanged(self):
        self.guardian.create_baseline(self.folder)
        result = self.guardian.compare_baseline()['changes']
        self.assertTrue(all(not value for value in result.values()))

    def test_symlink_file_never_read(self):
        (self.folder / 'link').symlink_to('/etc/passwd')
        result = g.snapshot(self.folder)
        self.assertNotIn('link', result['files'])
        self.assertIn('link', result['coverage']['skipped'])

    def test_symlink_directory_never_traversed(self):
        (self.folder / 'outside').symlink_to(self.base, target_is_directory=True)
        self.assertEqual(g.snapshot(self.folder)['coverage']['file_count'], 1)

    def test_reject_symlink_root(self):
        link = self.base / 'link'
        link.symlink_to(self.folder)
        with self.assertRaises(g.GuardianError):
            g.snapshot(link)

    def test_reject_symlink_parent(self):
        link = self.base / 'link'
        link.symlink_to(self.base)
        with self.assertRaises(g.GuardianError):
            g.snapshot(link / 'target')

    def test_fifo_not_opened(self):
        os.mkfifo(self.folder / 'fifo')
        data = g.snapshot(self.folder)
        self.assertIn('fifo', data['coverage']['skipped'])

    def test_default_exclusions(self):
        for name in g.EXCLUDED_DIRS:
            directory = self.folder / name
            directory.mkdir()
            (directory / 'ignored').write_text('x')
        self.assertEqual(g.snapshot(self.folder)['coverage']['file_count'], 1)

    def test_self_state_excluded(self):
        state = g.Guardian(self.folder / 'state')
        state.create_baseline(self.folder)
        state.save_report({'kind': 'test'})
        self.assertEqual(state.compare_baseline()['changes']['added'], [])

    def test_state_cannot_be_root(self):
        with self.assertRaises(g.GuardianError):
            g.snapshot(self.guardian.state, self.guardian.state)

    def test_limit_does_not_replace_baseline(self):
        self.guardian.create_baseline(self.folder)
        before = self.guardian.baseline_path.read_bytes()
        with patch('guardian.MAX_FILE_BYTES', 1):
            with self.assertRaises(g.GuardianError):
                self.guardian.create_baseline(self.folder)
        self.assertEqual(self.guardian.baseline_path.read_bytes(), before)

    def test_concurrently_changed_file_fails(self):
        import hashlib
        digest = hashlib.sha256()
        original_update = digest.update
        from unittest.mock import Mock
        fake = Mock()
        def update(chunk):
            original_update(chunk)
            (self.folder / 'a.txt').write_text('changed during scan')
        fake.update.side_effect = update
        fake.hexdigest.side_effect = digest.hexdigest
        with patch('guardian.hashlib.sha256', return_value=fake):
            with self.assertRaises(g.GuardianError):
                self.guardian.create_baseline(self.folder)
        self.assertFalse(self.guardian.baseline_path.exists())

    def test_concurrently_replaced_name_fails(self):
        from unittest.mock import Mock
        fake = Mock()
        def update(chunk):
            replacement = self.folder / 'replacement'
            replacement.write_text('replacement')
            replacement.replace(self.folder / 'a.txt')
        fake.update.side_effect = update
        with patch('guardian.hashlib.sha256', return_value=fake):
            with self.assertRaises(g.GuardianError):
                self.guardian.create_baseline(self.folder)
        self.assertFalse(self.guardian.baseline_path.exists())

    def test_symlink_replacement_changes_coverage(self):
        self.guardian.create_baseline(self.folder)
        (self.folder / 'a.txt').unlink()
        (self.folder / 'a.txt').symlink_to('/etc/passwd')
        changes = self.guardian.compare_baseline()['changes']
        self.assertEqual(changes['removed'], ['a.txt'])
        self.assertTrue(changes['coverage_changed'])

    def test_file_count_limit(self):
        with patch('guardian.MAX_FILES', 0):
            with self.assertRaises(g.GuardianError):
                g.snapshot(self.folder)

    def test_total_limit(self):
        with patch('guardian.MAX_TOTAL_BYTES', 1):
            with self.assertRaises(g.GuardianError):
                g.snapshot(self.folder)

    def test_entry_limit(self):
        with patch('guardian.MAX_ENTRIES', 0):
            with self.assertRaises(g.GuardianError):
                g.snapshot(self.folder)

    def test_cancel_no_baseline(self):
        self.guardian.cancel.set()
        with self.assertRaises(g.Cancelled):
            self.guardian.create_baseline(self.folder)
        self.assertFalse(self.guardian.baseline_path.exists())

    def test_permission_failure_not_clean_result(self):
        with patch('guardian.os.fwalk', side_effect=PermissionError('denied')):
            with self.assertRaises(g.GuardianError):
                self.guardian.create_baseline(self.folder)
        self.assertFalse(self.guardian.baseline_path.exists())

    def test_root_mismatch(self):
        old = g.snapshot(self.folder)
        new = copy.deepcopy(old)
        new['root'] = '/other'
        with self.assertRaises(g.GuardianError):
            g.compare(old, new)

    def test_policy_mismatch(self):
        old = g.snapshot(self.folder)
        new = copy.deepcopy(old)
        new['policy']['max_files'] += 1
        with self.assertRaises(g.GuardianError):
            g.compare(old, new)

    def test_reject_malicious_baseline(self):
        data = g.snapshot(self.folder)
        data['files']['../../escape'] = data['files']['a.txt']
        with self.assertRaises(g.GuardianError):
            g.validate_baseline(data)

    def test_reject_bad_hash(self):
        data = g.snapshot(self.folder)
        data['files']['a.txt']['sha256'] = 'not-a-hash'
        with self.assertRaises(g.GuardianError):
            g.validate_baseline(data)

    def test_reject_corrupt_json(self):
        self.guardian.baseline_path.write_text('{')
        with self.assertRaises(g.GuardianError):
            self.guardian.compare_baseline()

    def test_private_state_and_report(self):
        self.guardian.save_report({'kind': 'test'})
        self.assertEqual(self.guardian.state.stat().st_mode & 0o777, 0o700)
        self.assertEqual((self.guardian.state / 'last-report.json').stat().st_mode & 0o777, 0o600)

    def test_atomic_write_rejects_symlink(self):
        target = self.base / 'link'
        target.symlink_to(self.folder / 'a.txt')
        with self.assertRaises(g.GuardianError):
            g.atomic_json(target, {})
        self.assertEqual((self.folder / 'a.txt').read_text(), 'hello')

    def test_lock(self):
        self.guardian.acquire()
        other = g.Guardian(self.guardian.state)
        with self.assertRaises(g.GuardianError):
            other.acquire()
        self.guardian.release()
        other.acquire()
        other.release()

    def test_state_symlink_rejected(self):
        path = self.base / 'link'
        path.symlink_to(self.guardian.state)
        with self.assertRaises(g.GuardianError):
            g.Guardian(path)


class DiagnosticTests(unittest.TestCase):
    def test_address_scopes(self):
        for address in ('127.0.0.1:22', '[::1]:22', '[::ffff:127.0.0.1]:22'):
            self.assertEqual(g.endpoint_scope(address), 'loopback')
        for address in ('*:22', '0.0.0.0:22', '[::]:22'):
            self.assertEqual(g.endpoint_scope(address), 'wildcard')
        self.assertEqual(g.endpoint_scope('192.168.1.1:22'), 'interface')
        self.assertEqual(g.endpoint_scope('not-a-host:22'), 'unknown')

    def test_parse_ports(self):
        result = g.parse_ss('tcp LISTEN 0 128 127.0.0.1:5173 0.0.0.0:* users:(("node",pid=123,fd=4))\nudp UNCONN 0 0 [::]:5353 [::]:*')
        self.assertEqual(result[0]['scope'], 'loopback')
        self.assertIn('node', result[0]['process'])
        self.assertTrue(result[1]['process'].startswith('unknown'))

    def test_bad_ss_not_empty_success(self):
        with self.assertRaises(g.GuardianError):
            g.parse_ss('unexpected diagnostic')

    def test_missing_ss_unknown(self):
        with patch('guardian.shutil.which', return_value=None):
            ports, item = g.ports_check()
        self.assertEqual(ports, [])
        self.assertEqual(item['status'], 'unknown')

    def test_failed_ports_unknown(self):
        with patch('guardian.shutil.which', return_value='/usr/bin/ss'), patch('guardian.run_readonly', return_value={'ok': False, 'output': 'denied'}):
            self.assertEqual(g.ports_check()[1]['status'], 'unknown')

    def test_permission_denied_ufw_unknown(self):
        with patch('guardian.shutil.which', return_value='/usr/sbin/ufw'), patch('guardian.run_readonly', return_value={'ok': False, 'output': 'You need to be root'}):
            self.assertEqual(g.ufw_check()['status'], 'unknown')

    def test_ufw_active_not_proof_safe(self):
        with patch('guardian.shutil.which', return_value='/usr/sbin/ufw'), patch('guardian.run_readonly', return_value={'ok': True, 'output': 'Status: active\nLogging: on'}):
            self.assertEqual(g.ufw_check()['status'], 'info')

    def test_ufw_inactive_review(self):
        with patch('guardian.shutil.which', return_value='/usr/sbin/ufw'), patch('guardian.run_readonly', return_value={'ok': True, 'output': 'Status: inactive'}):
            self.assertEqual(g.ufw_check()['status'], 'review')

    def test_ssh_effective_options(self):
        responses = [{'ok': True, 'code': 0, 'output': 'active'}, {'ok': False, 'code': 3, 'output': 'inactive'},
                     {'ok': True, 'code': 0, 'output': 'permitrootlogin yes\npasswordauthentication yes\npubkeyauthentication yes\npermitemptypasswords no'}]
        with patch('guardian.shutil.which', side_effect=lambda name: '/usr/bin/' + name), patch('guardian.run_readonly', side_effect=responses):
            findings = g.ssh_checks()
        self.assertEqual(findings[0]['status'], 'review')
        self.assertEqual(findings[2]['status'], 'review')
        self.assertEqual(findings[-1]['status'], 'info')

    def test_nonexistent_ssh_service_not_inactive_claim(self):
        with patch('guardian.shutil.which', return_value='/mock'), patch('guardian.run_readonly', return_value={'ok': False, 'code': 4, 'output': 'inactive'}):
            items = g.ssh_checks()
        self.assertTrue(all(item['status'] == 'unknown' for item in items))

    def test_ssh_failed_config_unknown(self):
        with patch('guardian.shutil.which', return_value='/mock'), patch('guardian.run_readonly', return_value={'ok': False, 'code': 1, 'output': 'permission denied'}):
            self.assertEqual(g.ssh_checks()[-1]['status'], 'unknown')

    def test_fixed_argv_no_shell_no_password(self):
        with patch('guardian.subprocess.run') as command:
            command.return_value.stdout = 'ok'
            command.return_value.stderr = ''
            command.return_value.returncode = 0
            g.run_readonly(['/usr/bin/ss', '-H', '-lntup'])
        kwargs = command.call_args.kwargs
        self.assertNotIn('shell', kwargs)
        self.assertEqual(kwargs['timeout'], 10)
        self.assertEqual(kwargs['env']['LC_ALL'], 'C')

    def test_missing_diagnostic_does_not_crash(self):
        with patch('guardian.subprocess.run', side_effect=FileNotFoundError('missing')):
            self.assertFalse(g.run_readonly(['missing'])['ok'])

    def test_cancel_before_checks(self):
        event = threading.Event()
        event.set()
        with patch('guardian.ports_check') as check:
            with self.assertRaises(g.Cancelled):
                g.inspect_system(event)
            check.assert_not_called()


if __name__ == '__main__':
    unittest.main()
