#!/usr/bin/env python3
"""Splice trading copilot/crash/engine additions into NuLimitPyStudio.cs."""
import io, re, sys

CS = "native/NuLimitPyStudio.cs"

def esc(s):
    out = []
    for ch in s:
        o = ord(ch)
        out.append(ch if o < 128 else "\\u%04x" % o)
    return "".join(out)

def rd(p):
    with io.open(p, "r", encoding="utf-8", newline="") as f:
        return f.read()

with io.open(CS, "r", encoding="utf-8", newline="") as f:
    src = f.read()

part4 = rd("/tmp/tr_part4.cs")
part4a = rd("/tmp/tr_part4a.cs")
part4b = rd("/tmp/tr_part4b.cs")
part5 = rd("/tmp/tr_part5.cs")
part6 = rd("/tmp/tr_part6.cs")

part5 = part5.replace("Fu062A", "\\u062A").replace("Fu0627", "\\u0627")
part5 = part5.replace('(\'+\'"\'+__NLSITE+\'"\'+\')', "('__NLSITE__')")
part5 = part5.replace(".Replace(\"__NLSITE\", _crashSite);", ".Replace(\"__NLSITE__\", _crashSite);")
old_js = ("if(last!==prevLast){var idx=-1;for(var j=hist.length-1;j>=0&&j>hist.length-8;j--){if(hist[j]===prevLast){idx=j;break;}}\n"
          "if(idx>=0){for(var k=idx+1;k<vals.length&&k<vals.length;k++){if(vals[k]!==prevLast||k>idx){hist.push(vals[k]);}}}\n"
          "else{hist.push(last);}\n"
          "if(hist.length>300)hist=hist.slice(-300);upd();}}")
new_js = "if(last!==prevLast){hist.push(last);if(hist.length>300)hist=hist.slice(-300);upd();}}"
assert old_js in part5, "js suffix block not found"
part5 = part5.replace(old_js, new_js)
part5 = part5.replace(
    "            root.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });\n"
    "            root.RowDefinitions.Add(new RowDefinition { Height = new GridLength(1, GridUnitType.Star) });\n"
    "\n"
    "            ScrollViewer sv = new ScrollViewer();",
    "            root.RowDefinitions.Add(new RowDefinition { Height = new GridLength(1, GridUnitType.Star) });\n"
    "\n"
    "            ScrollViewer sv = new ScrollViewer();")
vb_start = part5.find('return @"(function(){')
vb_end = part5.find('})();"', vb_start)
assert vb_start > 0 and vb_end > vb_start, "verbatim js bounds"
assert '"' not in part5[vb_start + len('return @"'):vb_end], "double quote inside verbatim JS"

entries = '''
            l.Add(new StdlibItem { Name = "procs / system", Category = "system", Signature = "procs() |> table", DescEn = "Top 40 running Windows processes with name, PID, memory and window title.", DescFa = "@FA1@", Example = "procs() |> table" });
            l.Add(new StdlibItem { Name = "prices / market", Category = "market", Signature = "prices(\\"BTCUSDT,ETHUSDT\\")", DescEn = "Live multi-exchange crypto prices (Binance/MEXC/Bybit/OKX failover).", DescFa = "@FA2@", Example = "prices(\\"BTCUSDT,ETHUSDT,SOLUSDT\\") |> table" });
            l.Add(new StdlibItem { Name = "ema", Category = "ta", Signature = "seq |> ema(9)", DescEn = "Exponential moving average series of a numeric sequence.", DescFa = "@FA3@", Example = "range(1, 30) |> ema(9) |> stats" });
            l.Add(new StdlibItem { Name = "rsi", Category = "ta", Signature = "seq |> rsi(14)", DescEn = "Latest RSI momentum value (0-100) of a numeric sequence.", DescFa = "@FA4@", Example = "range(1, 40) |> rsi(14)" });
            l.Add(new StdlibItem { Name = "median", Category = "ta", Signature = "seq |> median", DescEn = "Statistical median of a numeric sequence.", DescFa = "@FA5@", Example = "range(1, 20) |> median" });
            l.Add(new StdlibItem { Name = "crash_stats", Category = "crash", Signature = "rounds |> crash_stats", DescEn = "Crash-round statistics: EMA, median10, mean10, streak below 2x, pct below 2x.", DescFa = "@FA6@", Example = "[1.2, 3.4, 1.1, 2.2] |> crash_stats" });
            l.Add(new StdlibItem { Name = "crash_estimate", Category = "crash", Signature = "rounds |> crash_estimate", DescEn = "Display-only weighted estimate (Next / Safe with 5% margin) - NOT a prediction, RNG game.", DescFa = "@FA7@", Example = "[1.2, 3.4, 1.1, 2.2] |> crash_estimate" });
            l.Add(new StdlibItem { Name = "risk", Category = "market", Signature = "risk(entry, stop, bal, riskPct, lev)", DescEn = "Futures position sizing: position, coin amount, margin, loss at SL, liq price.", DescFa = "@FA8@", Example = "risk(3120, 3095, 1000, 2, 10) |> table" });
            l.Add(new StdlibItem { Name = "alert", Category = "resilience", Signature = "msg |> alert", DescEn = "Tactical sound alarm (kernel32 Beep) and returns ALERT string.", DescFa = "@FA9@", Example = "stats |> alert" });
'''
fa = {
    "FA1": "لیست ۴۰ پروسه در حال اجرای ویندوز با نام، PID، حافظه و عنوان پنجره.",
    "FA2": "قیمت لایو چند ارز دیجیتال از صرافی‌ها با فیلور خودکار.",
    "FA3": "میانگین متحرک نمایی (EMA) روی دنباله عددی.",
    "FA4": "آخرین مقدار RSI مومنتوم از ۰ تا ۱۰۰.",
    "FA5": "میانه آماری دنباله عددی.",
    "FA6": "آمار دورهای بازی کرش: EMA، میانه و میانگین ۱۰ دور آخر، رگبار زیر ۲ ایکس و درصد زیر ۲ ایکس.",
    "FA7": "تخمین وزن‌دار فقط-نمایشی (Next و Safe با حاشیه ۵ درصد) — پیش‌بینی نیست، بازی RNG است!",
    "FA8": "حجم پوزیشن فیوچرز: حجم پوزیشن، مقدار کوین، مارجین، ضرر در حد ضرر و قیمت مایع‌سازی.",
    "FA9": "آلارم صوتی تاکتیکی با بیپ و بازگشت رشته هشدار.",
}
for k, v in fa.items():
    entries = entries.replace("@" + k + "@", esc(v))

def splice(anchor, chunk, label):
    global src
    n = src.count(anchor)
    assert n == 1, "anchor '%s' count=%d (%s)" % (anchor[:60], n, label)
    src = src.replace(anchor, chunk + anchor)

splice('            env["verify_gate"] = (PipeCallable)delegate(List<object> args, Dictionary<string, object> kw)\n',
       esc(part4).rstrip("\n") + "\n\n", "part4")

splice("    // =========================================================================\n    // 3. Pure Native C# WPF Tactical Desktop Window (Zero Browser!)\n",
       esc(part4a).rstrip("\n") + "\n\n", "part4a")

splice("        private static string HttpGet(string url, out string err)\n",
       esc(part4b).rstrip("\n") + "\n", "part4b")

marker2 = "            outerFrame.Child = root;\n            return outerFrame;\n        }\n"
assert src.count(marker2) == 1
src = src.replace(marker2, marker2 + esc(part5).rstrip("\n") + "\n")

splice("            page.Children.Add(_presetStrip);\n",
       "\n            // Beginner guide strip\n            page.Children.Add(BuildStudioGuideRow());\n", "guide")

anchor6 = "            return l;\n        }\n    }\n\n    internal static class Program"
assert src.count(anchor6) == 1
src = src.replace(anchor6, entries.rstrip("\n") + "\n" + esc(part6).rstrip("\n") + "\n\n    internal static class Program")

def rep(old, new, label, count=1):
    global src
    n = src.count(old)
    assert n == count, "edit '%s' count=%d expected %d" % (label, n, count)
    src = src.replace(old, new)

rep("using System.Runtime.InteropServices;", "using System.Reflection;\nusing System.Runtime.InteropServices;", "usings")

old_syms = '''            "BTCUSDT", "ETHUSDT", "SOLUSDT", "BNBUSDT", "XRPUSDT",
            "DOGEUSDT", "ADAUSDT", "AVAXUSDT", "LINKUSDT", "DOTUSDT"'''
new_syms = '''            "BTCUSDT", "ETHUSDT", "SOLUSDT", "BNBUSDT", "XRPUSDT",
            "DOGEUSDT", "ADAUSDT", "AVAXUSDT", "LINKUSDT", "DOTUSDT",
            "LTCUSDT", "DASHUSDT", "TRXUSDT", "ETCUSDT"'''
rep(old_syms, new_syms, "symbols")
rep("10 pairs x 4 TFs", "14 pairs x 4 TFs", "radar hint")
rep("Scanning 10 pairs", "Scanning 14 pairs", "radar placeholder")

rep("StackPanel left = new StackPanel { Orientation = Orientation.Horizontal, VerticalAlignment = VerticalAlignment.Center };\n            left.Children.Add(new TextBlock { Text = \"PAIR\"",
    "WrapPanel left = new WrapPanel { VerticalAlignment = VerticalAlignment.Center };\n            left.Children.Add(new TextBlock { Text = \"PAIR\"", "wrappanel")

rep("root.RowDefinitions.Add(new RowDefinition { Height = new GridLength(46) });",
    "root.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });", "toolbar row")

rep("new GridLength(138)", "new GridLength(150)", "feed row")

moon_btn = '''            _moonBtn = MakeTradePill("RISING", "", delegate(object s, RoutedEventArgs e2) { RunMoonScan(); });
            _moonBtn.Background = BrushOf(Color.FromArgb(46, 245, 158, 11));
            _moonBtn.BorderBrush = BrushOf(ColTradeWarn);
            _moonBtn.Foreground = BrushOf(Color.FromRgb(253, 230, 138));
            _moonBtn.FontWeight = FontWeights.Bold;
            left.Children.Add(_moonBtn);

'''
rep("            left.Children.Add(_soundBtn);\n", moon_btn + "            left.Children.Add(_soundBtn);\n", "moon btn")

rep("            navRow.Children.Add(_navStdlibBtn);",
    '            _navCrashBtn = CreatePillButton("", false, delegate { SwitchSection("crash"); });\n            navRow.Children.Add(_navCrashBtn);\n            navRow.Children.Add(_navStdlibBtn);', "nav crash")

rep('''            _tradeRoot.Visibility = sec == "trade" ? Visibility.Visible : Visibility.Collapsed;
            _studioRoot.Visibility = sec == "studio" ? Visibility.Visible : Visibility.Collapsed;
            _stdlibRoot.Visibility = sec == "stdlib" ? Visibility.Visible : Visibility.Collapsed;
            StylePill(_navTradeBtn, sec == "trade");
            StylePill(_navStudioBtn, sec == "studio");
            StylePill(_navStdlibBtn, sec == "stdlib");''',
    '''            _tradeRoot.Visibility = sec == "trade" ? Visibility.Visible : Visibility.Collapsed;
            _studioRoot.Visibility = sec == "studio" ? Visibility.Visible : Visibility.Collapsed;
            _stdlibRoot.Visibility = sec == "stdlib" ? Visibility.Visible : Visibility.Collapsed;
            _crashRoot.Visibility = sec == "crash" ? Visibility.Visible : Visibility.Collapsed;
            StylePill(_navTradeBtn, sec == "trade");
            StylePill(_navStudioBtn, sec == "studio");
            StylePill(_navStdlibBtn, sec == "stdlib");
            StylePill(_navCrashBtn, sec == "crash");''', "switch section")

rep('''            _tradeRoot = BuildTradingSection();
            _tradeRoot.Visibility = Visibility.Collapsed;

            bodySwitch.Children.Add(_studioRoot);
            bodySwitch.Children.Add(_stdlibRoot);
            bodySwitch.Children.Add(_tradeRoot);''',
    '''            _tradeRoot = BuildTradingSection();
            _tradeRoot.Visibility = Visibility.Collapsed;
            _crashRoot = BuildCrashSection();
            _crashRoot.Visibility = Visibility.Collapsed;

            bodySwitch.Children.Add(_studioRoot);
            bodySwitch.Children.Add(_stdlibRoot);
            bodySwitch.Children.Add(_tradeRoot);
            bodySwitch.Children.Add(_crashRoot);''', "build crash root")

rep("            StackPanel rightCluster = new StackPanel { Orientation = Orientation.Horizontal, VerticalAlignment = VerticalAlignment.Center };",
    "            StackPanel rightCluster = new StackPanel { Orientation = Orientation.Horizontal, VerticalAlignment = VerticalAlignment.Center };\n\n            rightCluster.Children.Add(BuildCopilotHeaderButton());", "copilot header btn")

rep('_navStdlibBtn.Content = _isFa ? "\\u062F\\u0633\\u062A\\u0648\\u0631\\u0627\\u062A \\u0645\\u0648\\u062A\\u0648\\u0631" : "Engine Stdlib";',
    '_navStdlibBtn.Content = _isFa ? "\\u062F\\u0633\\u062A\\u0648\\u0631\\u0627\\u062A \\u0645\\u0648\\u062A\\u0648\\u0631" : "Engine Stdlib";\n'
    '            _navCrashBtn.Content = _isFa ? "\\u062A\\u062D\\u0644\\u06CC\\u0644\\u06AF\\u0631 \\u06A9\\u0631\\u0634" : "Crash Analyzer";\n'
    '            _copilotBtn.Content = _isFa ? "\\u062F\\u0633\\u062A\\u06CC\\u0627\\u0631 \\u0647\\u0648\\u0634\\u0645\\u0646\\u062F" : "Nova AI";', "labels")

src = src.replace("Height = 24,", "Height = 26,")

rep(", 9.5, MutedCol", ", 11, MutedCol", "axis labels", count=2)
rep(", 10.5, SubtleCol, 0)", ", 12, SubtleCol, 0)", "chart head")
rep(", 10.5, Colors.White, 0)", ", 12, Colors.White, 0)", "chart ohlc")
rep("y - 5, 9.5, col, 0)", "y - 5, 11, col, 0)", "level label")
rep("9.5, Color.FromRgb(8, 10, 12), 2)", "11, Color.FromRgb(8, 10, 12), 2)", "price tag")

fmap = {8.5: 10.0, 9: 10.5, 9.5: 11.0, 10: 11.5, 10.5: 12.0, 11: 12.5, 11.5: 13.0, 12: 13.5, 12.5: 14.0, 13: 14.5}
def fsub(m):
    v = float(m.group(1))
    nv = fmap.get(v, v if v >= 14 else v + 1.0)
    return "FontSize = " + ("%g" % nv)
src, nsw = re.subn(r"FontSize = ([0-9]+(?:\\.[0-9]+)?)".replace("\\\\", "\\"), fsub, src)
print("font sweeps:", nsw)

raw = src.encode("utf-8")
bad = sum(1 for b in raw if b > 127)
assert bad == 0, "non-ascii bytes: %d" % bad

with io.open(CS, "w", encoding="utf-8", newline="") as f:
    f.write(src)
print("OK lines:", src.count("\n") + 1)
