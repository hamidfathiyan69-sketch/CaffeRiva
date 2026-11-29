==========================================================
  SAYNAA STUDIO  |  نسخه پرتابل ویندوز ۱۱
  IDE بومی C++ برای زبان ساینا - بدون نصب، بدون وابستگی
==========================================================

شروع سریع (فارسی):
  1) فایل SaynaaStudio.exe را دابل‌کلیک کنید - همین!
  2) پوشه examples خودکار در پنل چپ (EXPLORER) باز می‌شود
  3) روی هر فایل دابل‌کلیک کنید تا در ادیتور سمت راست باز شود
  4) دکمه سبز-آبی RUN (یا کلید F5) اسکریپت را اجرا می‌کند و
     خروجی زنده در پنل OUTPUT پایین می‌آید
  5) Ctrl+S ذخیره | Ctrl+N فایل جدید | Ctrl+O بازکردن پوشه

امکانات تاکتیکی:
  - سایدبار چپ: درخت فایل‌ها/کلاس‌ها (پوشه را با OPEN FOLDER عوض کنید)
  - ادیتور راست: سینتکس‌هایلایت ساینا + فونت بزرگ Consolas
  - Ctrl + چرخ ماوس = بزرگ/کوچک شدن فونت ادیتور (70% تا 300%)
  - SNIPPETS: قالب‌های آماده (پرینت/ریجکس، کلاس OOP، حلقه، JSON)
  - درگ‌و‌دراپ فایل .sa داخل پنجره = باز شدن فوری
  - کنسول پایین: خروجی زنده + کد خروج پروسه
  - سایدبار با موس قابل تغییر اندازه است (لبه بین دو پنل)

نکته مهم و صادقانه:
  - موتور اجرا = saynaa.exe (مفسر رسمی زبان ساینا، 65/65 تست پاس)
  - اسکریپت‌های اندرویدی (activity, layout, toast...) فقط در
    SaynaaIDE روی اندروید اجرا می‌شوند؛ اینجا بخش زبانی/کنسولی کار می‌کند.
  - سازنده زبان: Mahdiware (github.com/Mahdiware/saynaa-lang)

فایل‌ها:
  SaynaaStudio.exe  - محیط توسعه (C++ خالص Win32, ~500KB)
  saynaa.exe        - مفسر زبان (~1MB, PCRE2 استاتیک)
  examples\         - ۵ اسکریپت آماده اجرا
  run_ide.bat       - اجرای سریع IDE

Quick start (English):
  1) Double-click SaynaaStudio.exe
  2) examples folder auto-loads in the left EXPLORER
  3) Double-click a script, press F5 (RUN) - output shows in OUTPUT pane
  4) Ctrl+S save, Ctrl+N new, Ctrl+O open folder, Ctrl+wheel = font zoom

==========================================================
  Telegram: https://t.me/NuLimit
==========================================================


==========================================================
  v2 WHAT'S NEW  |  تغییرات نسخه ۲
==========================================================
  [+] .syp project support: OPEN a .syp or double-click it
      in the EXPLORER -> auto-extracts and loads the project
      (same zip format as the Android SaynaaIDE)
  [+] DemoProject.syp included - double-click it to test!
  [+] Line-number gutter with caret-line highlight
  [+] Find bar: Ctrl+F, Enter = next, Esc = close
  [+] RUN button becomes STOP while a script is running
  [+] Tree context menu (right-click): Open / Run / Reveal
  [+] Draggable OUTPUT splitter (vertical resize)
  [+] Ln/Col live status, modified-dot in title, hover toolbar
  [+] Full visual redesign (modern dark, flat borders, no 3D edges)

ALL CONTROLS
  RUN/STOP, NEW, OPEN, SAVE, SAVE AS, SNIPPETS (6), OPEN FOLDER,
  tree dbl-click, tree right-click, find bar, splitters,
  Ctrl+wheel zoom, drag & drop, Ctrl+S/N/O/F, Ctrl+Shift+S
==========================================================


==========================================================
  v3 WHAT'S NEW  |  نسخه ۳ - تم VS Code
==========================================================
  [!] FIXED: toolbar buttons were hidden behind the header
      (z-order bug) - all buttons now visible & working
  [!] FIXED: editor background forced dark (was white)
  [+] FULL VS Code Dark Modern theme:
      - real menu bar: File / Edit / View / Run / Help
        (dark menus on Win10/11 via uxtheme ForceDark)
      - blue status bar #007ACC: left=status, right=Ln/Col/zoom
      - editor tab strip with close X + dirty dot + blue accent
      - Dark+ syntax: keywords #569CD6, control #C586C0 purple,
        strings #CE9178, comments #6A9955, numbers #B5CEA8,
        builtins #DCDCAA, gutter #1F1F1F with #858585 numbers
      - dark title bar + border via DWM (Win11)
      - primary RUN button #0E639C -> turns red STOP while running
  [+] Global keyboard accelerators (work anywhere in the app):
      F5 run/stop, Ctrl+S save, Ctrl+Shift+S save as, Ctrl+N new,
      Ctrl+O open, Ctrl+F find, Ctrl+Z undo, Ctrl+Y redo, Ctrl+A all
  [+] View menu: zoom in/out/reset, toggle output panel
  [+] Edit menu: undo/redo/select all/find
==========================================================
