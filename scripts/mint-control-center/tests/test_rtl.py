"""Persian shaping/BiDi regressions. No Tk/display or system pip packages needed."""
from pathlib import Path
import sys
import unittest
from unittest.mock import Mock
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from rtl import visual, visual_lines, VisualDialogs
from core import ACTIONS, Workbench


class RenderingTests(unittest.TestCase):
    def test_known_joined_glyph_order(self):
        # Salaam: seen-initial + lam-alef-final + meem-isolated, visual order.
        self.assertEqual(visual('سلام'), '\ufee1\ufefc\ufeb3')

    def test_persian_letters_are_joined(self):
        result = visual('بررسی وضعیت')
        self.assertNotEqual(result, 'بررسی وضعیت'[::-1])
        self.assertTrue(any('\ufb50' <= c <= '\ufeff' for c in result))

    def test_english_is_byte_for_byte_unchanged(self):
        for text in ('npm run build', '/home/cafferiva/Projects/CaffeRiva',
                     'https://github.com/a/b.git', 'Node v22.23.5 / npm 10.9.9', ''):
            self.assertEqual(visual(text, columns=16), text)

    def test_mixed_tool_name(self):
        for token in ('Node/npm', 'Build', 'Git', 'apt/dpkg', '127.0.0.1:5173'):
            self.assertIn(token, visual('بررسی ' + token + ' انجام شد'))

    def test_mixed_absolute_path_leading_slash_preserved(self):
        path = '/home/cafferiva/Projects/CaffeRiva'
        self.assertIn(path, visual('مسیر: ' + path))

    def test_mixed_url(self):
        url = 'http://127.0.0.1:5173/'
        self.assertIn(url, visual('سایت آماده است: ' + url))

    def test_multiline_order_and_empty_lines_preserved(self):
        logical = 'سلام\n\nNode/npm\nبررسی وضعیت'
        lines = visual(logical).split('\n')
        self.assertEqual(len(lines), 4)
        self.assertEqual(lines[0], visual('سلام'))
        self.assertEqual(lines[1:3], ['', 'Node/npm'])
        self.assertEqual(lines[3], visual('بررسی وضعیت'))

    def test_logical_wrap_before_bidi(self):
        first, second = 'این متن برای بررسی', 'نمایش فارسی است'
        self.assertEqual(visual(first + ' ' + second, columns=len(first)),
                         visual(first) + '\n' + visual(second))

    def test_isolate_controls_do_not_crash(self):
        self.assertIn('npm', visual('بررسی \u2066npm\u2069 انجام شد'))

    def test_all_button_labels(self):
        for title, detail in ACTIONS.values():
            self.assertTrue(visual(title))
            self.assertTrue(visual(detail, columns=68))

    def test_dialog_only_converts_message_not_wm_title(self):
        native = Mock()
        native.askyesno.return_value = False
        dialogs = VisualDialogs(native)
        parent = object()
        self.assertFalse(dialogs.askyesno('تأیید', 'سلام', parent=parent))
        native.askyesno.assert_called_once_with('تأیید', visual('سلام'), parent=parent)

    def test_all_dialog_types(self):
        native = Mock()
        dialogs = VisualDialogs(native)
        for name in ('showinfo', 'showerror', 'showwarning'):
            getattr(dialogs, name)('عنوان', 'سلام')
            getattr(native, name).assert_called_once_with('عنوان', visual('سلام'))

    def test_alignment_flag(self):
        self.assertEqual([rtl for _, rtl in visual_lines('سلام\nnpm run build')], [True, False])

    def test_display_does_not_change_backend_logs(self):
        import tempfile
        with tempfile.TemporaryDirectory() as directory:
            workbench = Workbench(home=directory)
            text = 'بررسی Node/npm در /home/cafferiva/Projects/CaffeRiva'
            workbench.runner.write(text)
            _ = visual(text)
            self.assertEqual(workbench.runner.log.read_text(), text + '\n')


if __name__ == '__main__':
    unittest.main()
