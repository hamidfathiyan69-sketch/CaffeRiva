==========================================================
  Saynaa Portable for Windows 11  |  نسخه پرتابل ساینا
==========================================================

WHAT IS THIS?
  saynaa.exe = the official Saynaa language interpreter
  (Mahdiware/saynaa-lang), compiled for 64-bit Windows.
  100% portable: no installation, no dependencies.
  Build: zig cc (LLVM) + static PCRE2 (regex enabled).

HOW TO RUN
  1) Double-click  run.bat        (interactive demo)
  2) Or in PowerShell/CMD:
       .\saynaa.exe examples\hello_win11.sa
       .\saynaa.exe myscript.sa

WRITE YOUR OWN
  Any text editor (VS Code / Notepad). Save as .sa, run:
       .\saynaa.exe file.sa

WHAT'S INCLUDED
  saynaa.exe          - interpreter (x64 Windows, 1.0 MB)
  run.bat             - demo launcher
  examples\           - runnable samples (lists, maps,
                        regex, time, classes/OOP)
  LICENSE             - MIT (c) Mohamed Abdifitaah Jama

IMPORTANT - HONEST NOTE
  This is the Saynaa LANGUAGE runtime for Windows.
  The SaynaaIDE app (editor + APK builder) is written for
  ANDROID and uses android.* APIs (activity, views...),
  so those IDE scripts only run inside the Android IDE.
  To use the full IDE on a PC you need an Android emulator
  (e.g. BlueStacks / LDPlayer) and the IDE APK from the
  project author: https://github.com/Mahdiware/saynaa-ide

SECURITY NOTE (from source review)
  The saynaa-ide repo publicly contains signing keystores
  (keys/platform.pk8, keys/testkey.pk8). Anyone can sign
  APKs as "platform". Treat all APKs built with it
  accordingly and never trust platform-signed apps.

Enjoy!  |  Telegram: https://t.me/NuLimit
==========================================================
