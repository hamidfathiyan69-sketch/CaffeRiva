"""Real Tk widget smoke tests; CI runs under Xvfb, local headless runs skip."""
import os
from pathlib import Path
import sys
import tempfile
import unittest
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))


class GuiTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        try:
            import tkinter as tk
            probe = tk.Tk()
            probe.destroy()
        except (ImportError, RuntimeError) as error:
            if os.environ.get('REQUIRE_TK_TESTS'):
                raise
            raise unittest.SkipTest('Tk/display unavailable: ' + str(error))
        except Exception as error:
            if os.environ.get('REQUIRE_TK_TESTS'):
                raise
            raise unittest.SkipTest('Tk/display unavailable: ' + str(error))

    def setUp(self):
        import tkinter as tk
        from app import App
        from core import Workbench
        self.temp = tempfile.TemporaryDirectory()
        self.root = tk.Tk()
        self.workbench = Workbench(home=self.temp.name)
        self.app = App(self.root, self.workbench)
        self.root.update()

    def tearDown(self):
        self.workbench.stop_server()
        self.workbench.release()
        self.root.destroy()
        self.temp.cleanup()

    def test_button_text_is_visual(self):
        from core import ACTIONS
        from rtl import visual
        self.assertEqual(self.app.buttons[0].cget('text'), visual(ACTIONS['prepare'][0]))
        self.assertEqual(self.app.stop_button.cget('text'), visual('توقف سایتِ همین پنل'))

    def test_stringvar_initial_and_updates(self):
        from rtl import visual
        self.assertEqual(self.app.status.get(), visual('آماده — هیچ نصبی بدون تأیید شروع نمی‌شود'))
        self.app.status.set('بررسی Node/npm')
        self.assertEqual(self.app.status.get(), visual('بررسی Node/npm'))
        self.assertIn('Node/npm', self.app.status.get())

    def test_log_visual_only_and_no_second_wrap(self):
        from rtl import visual
        self.app.append('سلام\nnpm run build')
        text = self.app.output.get('1.0', 'end')
        self.assertIn(visual('سلام'), text)
        self.assertIn('npm run build', text)
        self.assertEqual(self.app.output.cget('wrap'), 'none')
        position = self.app.output.search(visual('سلام'), '1.0')
        self.assertIn('rtl', self.app.output.tag_names(position))
        self.assertNotIn(visual('سلام'), self.workbench.runner.log.read_text())


if __name__ == '__main__':
    unittest.main()
