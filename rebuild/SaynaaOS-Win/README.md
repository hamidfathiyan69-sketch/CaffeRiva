# Saynaa OS v0.0.6 — Windows Native C++20 Edition (`SaynaaOS.exe`)

نسخهٔ بومی ویندوز (**Modern C++20 + Win32 GDI**) از پروژهٔ سیستم‌عامل آموزشی **Saynaa OS v0.0.6** (تحت مجوز MIT)، طراحی‌شده برای کامپایل مستقیم داخل **VS Code** و تولید فایل اجرایی مستقل **`SaynaaOS.exe`** بدون نیاز به هیچ کتابخانهٔ خارجی، GRUB، NASM یا ابزارهای لینوکسی.

---

## راهنمای سریع بیلد در ویندوز با VS Code (تولید `SaynaaOS.exe`)

### پیش‌نیاز (فقط یکی از کامپایلرهای استاندارد C++ ویندوز کافی است)
اسکریپت هوشمند `build_windows.bat` به‌صورت خودکار کامپایلر نصب‌شده روی سیستم شما را تشخیص می‌دهد:
1. **Visual Studio 2022 / Build Tools** (بستهٔ *Desktop development with C++* — `cl.exe`)؛ اسکریپت حتی بدون باز کردن Developer Command Prompt، خودش مسیر را با `vswhere.exe` پیدا می‌کند.
2. **MinGW-w64 / MSYS2** (`g++.exe` — خروجی کاملاً استاتیک و تک‌فایلی بدون نیاز به DLL اضافه می‌سازد).
3. **LLVM Clang** (`clang++.exe`).

### روش ۱: داخل VS Code (با کلید میانبر)
1. پوشهٔ `SaynaaOS-Win` را در **VS Code** باز کنید (`File -> Open Folder...`).
2. کلید **`Ctrl + Shift + B`** را بزنید.
3. فایل‌های اجرایی نهایی بلافاصله در پوشهٔ `dist` ساخته می‌شوند و ۳۶ تست خودکار کرنل اجرا می‌گردد:
   - **`dist\SaynaaOS.exe`** — نسخهٔ گرافیکی دسکتاپ ویندوز (پنجرهٔ واقعی `1024×768` با فریم‌بافر ۳۲ بیتی VBE، منوی بالای پنجره، نشانگر چشمک‌زن، تغییر مقیاس فونت و تم رنگی، خروجی اسکرین‌شات `.bmp` و استخراج ایمیج `disk.img`).
   - **`dist\SaynaaOS-cli.exe`** — نسخهٔ کنسول/ترمینال برای اجرا داخل PowerShell یا CMD.
4. برای اجرا یا دیباگ مستقیم از داخل VS Code کلید **`F5`** را بزنید.

### روش ۲: با یک دابل‌کلیک یا ترمینال
کافی است روی فایل **`build_windows.bat`** دابل‌کلیک کنید یا در ترمینال VS Code دستور زیر را بزنید:
```bat
.\build_windows.bat
.\dist\SaynaaOS.exe
```

### روش ۳: با CMake (اختیاری)
```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

---

## معماری فنی (C++20)

| زیرسیستم | فایل‌ها | شرح پیاده‌سازی |
| --- | --- | --- |
| **HAL / Framebuffer** | `src/hal/framebuffer.cpp`, `font8x8.hpp` | فریم‌بافر گرافیکی `1024×768×32bpp`، فونت پیکسلی `8×8`، اسکرول عمودی واقعی، مقیاس `1x/2x/3x`، ۴ تم رنگی و ذخیرهٔ مستقیم `.bmp` |
| **HAL / PMM & Timer** | `src/hal/memory.cpp`, `serial_timer.cpp` | مدیریت حافظهٔ فیزیکی صفحه‌ای ۴ کیلوبایتی (Bitmap Allocator روی ۳۲ مگابایت RAM شبیه‌سازی‌شده)، تایمر ۱۰۰ هرتز PIT و لاگ سریال `serial.log` |
| **VFS & Ext2** | `src/fs/vfs.cpp`, `ext2.cpp`, `devfs.cpp` | درایور واقعی فایل‌سیستم **ext2** + سازندهٔ درحافظهٔ ایمیج استاندارد `ext2` (تأییدشده با `e2fsck` بدون خطا) + `/dev` (`kbd`, `null`, `zero`, `uptime`, `meminfo`) + فضای نوشتنی RamFS در `/home` و `/tmp` |
| **Scheduler & Syscalls** | `src/sys/process.cpp`, `syscall.cpp` | زمان‌بند حلقوی **Round-Robin** و پیاده‌سازی کامل تمام ۱۳ فراخوانی سیستمی نسخهٔ `0.0.6` به‌همراه فراخوانی‌های نوشتن/ساخت پوشه |
| **Userspace & Shell** | `src/userspace/shell.cpp`, `programs.cpp` | پوستهٔ تعاملی `/bin/shell` با تاریخچهٔ دستورات (`Up/Down`)، تکمیل خودکار با `Tab`، کلیپ‌بورد `Ctrl+V` و ۲۴ برنامهٔ کاربردی در `/bin` |
| **Win32 Desktop Host** | `src/platform/win32_window.cpp` | پنجرهٔ بومی ویندوز با رندر بدون پرش (Double-Buffered `StretchDIBits`)، پشتیبانی از DPI بالا (Per-Monitor V2)، حالت تمام‌صفحه (`F11`) و منوی بومی ویندوز |

---

## دستورات داخل پوستهٔ Saynaa OS

```text
help          نمایش تمام برنامه‌های /bin و راهنما
sysinfo       گزارش کامل کرنل، حافظهٔ PMM، فایل‌سیستم ext2 و فریم‌بافر
ls [-l]       نمایش محتویات پوشه (همراه با inode و حجم با -l)
tree [/]      نمایش درختی کل فایل‌سیستم
cd <dir>      تغییر مسیر کاری (مثلاً cd /home/user یا cd /etc)
pwd           نمایش مسیر کاری فعلی
cat <file>    نمایش محتوای فایل (مثلاً cat /etc/motd یا cat /dev/meminfo)
hexdump <f>   نمایش هگزادسیمال باینری/ELF (مثلاً hexdump /bin/shell)
write <f> <t> نوشتن متن داخل فایل در /home یا /tmp
mkdir / rm    ساخت یا حذف پوشه/فایل در /home و /tmp
ps / mem      نمایش پردازش‌های زمان‌بند Round-Robin و وضعیت فریم‌های ۴K حافظه
theme <name>  تغییر تم نمایشگر: white | green | amber | cyan
scale <1|2|3> تغییر مقیاس فونت پیکسلی 8x8
export-disk   ذخیرهٔ ایمیج واقعی ext2 روی هارد ویندوز (disk.img)
screenshot    ذخیرهٔ تصویر 1024x768 صفحه به فرمت BMP
hello / clear اجرای تست syscall اصلی و پاک‌سازی صفحه
exit          خروج امن از سیستم‌عامل
```

---

## مجوز (License)
تحت مجوز آزاد **MIT License** — مطابق پروژهٔ اصلی `Saynaa OS`.
