"""Isolated real installer tests; system Tk is the only prerequisite, no sudo."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from guardian import Guardian


class InstallerTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        result = subprocess.run(['/usr/bin/python3', '-c', 'import tkinter'], capture_output=True)
        if result.returncode or os.geteuid() == 0:
            if os.environ.get('REQUIRE_TK_TESTS'):
                raise AssertionError('System Tk + non-root user required for installer tests')
            raise unittest.SkipTest('System Tk unavailable or root')

    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.home = Path(self.temp.name) / 'home with spaces'
        self.home.mkdir()
        self.env = {**os.environ, 'HOME': str(self.home),
                    'XDG_CONFIG_HOME': str(self.home / '.config'), 'XDG_DATA_HOME': str(self.home / '.local/share')}
        self.script = Path(__file__).resolve().parents[1] / 'install.sh'

    def tearDown(self):
        self.temp.cleanup()

    def install(self):
        return subprocess.run(['/bin/bash', str(self.script)], env=self.env, stdin=subprocess.DEVNULL,
                              capture_output=True, text=True, timeout=30)

    def test_install_update_preserves_data(self):
        first = self.install()
        self.assertEqual(first.returncode, 0, first.stdout + first.stderr)
        install = self.home / '.local/share/cafferiva-security-guardian'
        self.assertTrue((install / 'guardian.py').is_file())
        self.assertTrue((install / 'vendor/bidi/algorithm.py').is_file())
        launcher = self.home / '.local/share/applications/linux-security-guardian.desktop'
        self.assertIn('Exec=/usr/bin/python3 "', launcher.read_text())
        self.assertFalse((self.home / '.config/autostart/linux-security-guardian.desktop').exists())
        state = self.home / '.local/state/cafferiva-security-guardian'
        self.assertFalse((state / 'baseline.json').exists())
        (state / 'baseline.json').write_text('preserve this baseline')
        second = self.install()
        self.assertEqual(second.returncode, 0, second.stdout + second.stderr)
        self.assertEqual((state / 'baseline.json').read_text(), 'preserve this baseline')
        self.assertEqual(len(list(install.parent.glob('cafferiva-security-guardian.previous-*'))), 1)

    def test_install_obeys_app_lock(self):
        guardian = Guardian(self.home / '.local/state/cafferiva-security-guardian')
        guardian.acquire()
        try:
            result = self.install()
            self.assertNotEqual(result.returncode, 0)
            self.assertIn('Close the guardian', result.stderr + result.stdout)
        finally:
            guardian.release()


if __name__ == '__main__':
    unittest.main()
