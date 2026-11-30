"""Visual-only Persian rendering for Tk 8.6 (which lacks Arabic shaping/BiDi).

Never pass visual strings to subprocesses, JSON reports or on-disk logs.
Logical text is wrapped BEFORE shaping/reordering, not after it.
"""
import re
import textwrap

from vendor.arabic_reshaper import ArabicReshaper
from vendor.bidi.algorithm import get_display

ARABIC = re.compile(r"[\u0600-\u06ff\u0750-\u077f\u08a0-\u08ff\ufb50-\ufdff\ufe70-\ufeff]")
# python-bidi's pure-Python algorithm predates isolate controls. They are not
# meaningful in our read-only UI; strip only from the DISPLAY copy.
# Direction marks keep leading slashes and punctuation attached to Latin paths,
# URLs, versions and tool names inside a Persian paragraph.
LATIN_TOKEN = re.compile(r"(?=[A-Za-z0-9_./~:@%+?=&#!$\\-]*[A-Za-z0-9])[A-Za-z0-9_./~:@%+?=&#!$\\-]+")
ISOLATES = re.compile(r"[\u2066-\u2069]")
RESHAPER = ArabicReshaper(configuration={
    "delete_harakat": False,
    "shift_harakat_position": True,
    "support_ligatures": True,
})


def has_arabic(text):
    return bool(ARABIC.search(str(text)))


def visual_lines(text, columns=None):
    """Yield (visual line, is_rtl) without touching Latin-only commands/paths."""
    for line in str(text).split("\n"):
        if not has_arabic(line):
            yield line, False
            continue
        logical = ISOLATES.sub("", line)
        chunks = textwrap.wrap(logical, width=max(16, columns),
                               break_long_words=False, break_on_hyphens=False,
                               replace_whitespace=False) if columns else [logical]
        for chunk in chunks or [""]:
            protected = LATIN_TOKEN.sub(lambda match: "\u200e" + match.group() + "\u200e", chunk)
            yield get_display(RESHAPER.reshape(protected)), True


def visual(text, columns=None):
    return "\n".join(line for line, _ in visual_lines(text, columns))


class VisualDialogs:
    """Keep Tk messagebox conversion at the UI boundary, not in backend data."""
    def __init__(self, messagebox):
        self.messagebox = messagebox

    def _show(self, kind, title, message, **kwargs):
        # Window-manager titles are rendered by Cinnamon/Pango, not Tk labels.
        return getattr(self.messagebox, kind)(title, visual(message, columns=68), **kwargs)

    def askyesno(self, title, message, **kwargs):
        return self._show("askyesno", title, message, **kwargs)

    def showinfo(self, title, message, **kwargs):
        return self._show("showinfo", title, message, **kwargs)

    def showwarning(self, title, message, **kwargs):
        return self._show("showwarning", title, message, **kwargs)

    def showerror(self, title, message, **kwargs):
        return self._show("showerror", title, message, **kwargs)
