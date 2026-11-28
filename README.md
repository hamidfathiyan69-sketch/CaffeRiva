# NuLimitPy v2.0 — Tactical Pipeline IDE & Execution Trace Studio

Telegram: **[https://t.me/NuLimit](https://t.me/NuLimit)**

**NuLimitPy** combines a zero-dependency functional pipeline DSL & AST interpreter (`engine/nulimitpy_engine.py`) with a 60fps interactive execution trace waterfall (`src/components/ui/agent-trace.tsx`) and an automated standalone desktop `.EXE` packaging pipeline for VS Code.

---

## ویژگی‌های کلیدی (Key Capabilities)

- **NuLimitPy Engine (`engine/nulimitpy_engine.py`):**
  - واژه‌شکن اختصاصی (`tokenize`)، تجزیه‌گر گرامری (`Parser` / AST)، تحلیل‌گر هوشمند کد ایستا (`analyze_ast`) و موتور اجرای زنجیره‌ای (`|>`).
  - پردازش موازی چندرشته‌ای واقعی (`par_map`) با ثبت تایم‌لاین تک‌تک تردها در نمودار.
  - تحمل خطا و تلاش مجدد خودکار (`retry_stage`) با نمایش نشانگر `×n` و نوار خطای قرمز در تریس.
  - اسکن فایل‌های پروژه (`files`)، جستجوی عبارات باقاعده (`grep`)، آمار دقیق (`stats`)، جدول‌بندی (`table`) و هش امنیتی (`sha256`).
- **رابط کاربری تاکتیکی و آنالیز تریس (`AgentTrace`):**
  - تایم‌لاین تعاملی با قابلیت جابه‌جایی عقربه زمان (Scrubbing)، خط‌کش زمانی زیر-میلی‌ثانیه تا ثانیه، بازرس مرحله (Span Inspector)، نمایش درخت AST و زبان دوگانه (فارسی / انگلیسی).
  - برندینگ بالای منو با عنوان **NuLimitPy** به همراه آیکون تلگرام سه‌بعدی برجسته با حاشیه نورپردازی ملایم متصل به `https://t.me/NuLimit`.
- **آماده برای بیلد نهایی `.EXE` در VS Code:**
  - تنظیمات کامل `.vscode/tasks.json` و `.vscode/launch.json` به همراه اسکریپت خودکار `scripts/build_exe.py` و `build_exe.bat`.

---

## اجرا در محیط توسعه (Run Locally in VS Code)

```bash
# 1. Install frontend packages
npm install

# 2. Start Python NuLimitPy Engine API (Terminal 1)
npm run dev:engine

# 3. Start Vite UI Dev Server (Terminal 2)
npm run dev
```

---

## ساخت فایل اجرایی نهایی ویندوز (`NuLimitPy.exe`) در VS Code

### روش ۱: میان‌بر مستقیم در VS Code
پوشه پروژه را در **VS Code** باز کنید و کلیدهای **`Ctrl + Shift + B`** را فشار دهید. تسک پیش‌فرض (`NuLimitPy: Build Final .EXE (PyInstaller)`) به صورت خودکار:
1. آیکون اختصاصی `assets/nulimitpy.ico` را تولید می‌کند؛
2. رابط کاربری وب را با `npm run build` بیلد می‌گیرد؛
3. موتور پایتون + رابط کاربری را با `PyInstaller` در یک فایل مستقل `release/NuLimitPy.exe` بسته‌بندی می‌کند.

### روش ۲: اجرای مستقیم از ترمینال
```bash
# Windows / Linux / macOS
python scripts/build_exe.py

# Or on Windows CMD / PowerShell:
.\build_exe.bat
```

---

## 📈 Tactical Crypto Trading Terminal (Native C#)

از **نسخه ۲.۰** برنامه یک **ترمینال معاملاتی کامل** داخل همان `NuLimitPy.exe` خالص C# دارد (تب «ترمینال ترید» در نوار بالا):

- **دیتای زنده کندل** از ۵ صرافی با failover خودکار: `Binance Vision → Binance → MEXC → Bybit → OKX` (REST + TLS 1.2، بدون هیچ کتابخانه خارجی)
- **۱۰ نماد پرنوسان**: BTC، ETH، SOL، BNB، XRP، DOGE، ADA، AVAX، LINK، DOT × **۴ تایم‌فریم**: `1m / 5m / 15m / 1h`
- **موتور سیگنال فیوچرز دوطرفه** (LONG / SHORT) با امتیاز −۱۰۰..+۱۰۰ از: پشته EMA(9/21/50)، MACD(12,26,9)، RSI(14)، استوکاستیک، بولینگر، الگوی کندل (Engulfing/Hammer/Shooting Star) و تأیید حجم
- **خروجی دقیق معامله**: قیمت ورود، حد ضرر (مبتنی بر ATR)، سه حد سود TP1/TP2/TP3، لوریج پیشنهادی و plan اجرایی (درصد خروج در هر TP)
- **چارت کندل‌استیک زنده** رسم‌شده مستقیم با WPF `DrawingContext` + EMAها + خطوط Entry/SL/TP + کراس‌هیر
- **رادار تاکتیکی**: رتبه‌بندی بهترین فرصت‌ها با توافق چند‌تایم‌فریمی
- **آلارم صوتی + فلش تسک‌بار** برای سیگنال‌های بالای ۷۰٪ اعتماد (کول‌داون ۱۵ دقیقه)
- **ماشین‌حساب حجم پوزیشن و ریسک**: بالانس، درصد ریسک و لوریج → حجم پوزیشن، مارجین، حداکثر ضرر و مایع‌سازی تقریبی
