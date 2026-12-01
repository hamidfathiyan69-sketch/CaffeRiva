# Enfejar Tactical — Windows `.exe` Crash Monitor (C# / WPF / WebView2)

A **Windows executable that runs like a browser**: manual URL box, opens the crash
site in a real Chromium (WebView2) window, and shows a **small floating, always-on-top
monitor** with the tactical number — a *lower / earlier* ("عقب‌تر") cashout suggestion
instead of a pinpoint prediction.

> Predict `2.55×` → suggest `~1.90×`. The margin is a safety cushion, **not** a
> prediction of the outcome (crash games are random). Never stake what you can't
> afford to lose.

This is the same tactical engine used by the React monitor and the standalone
`tactical-crash.mjs`, consolidated into one C# desktop app — matching the
`EnfejarCrash` project layout (the `src.rar` you shared is the built output of this).

## Build the `.exe` (on Windows, with .NET 8 SDK)
```bash
cd enfejar-crash
dotnet publish src/EnfejarCrash.App/EnfejarCrash.App.csproj -c Release -r win-x64 --self-contained true -o publish
# run: publish\EnfejarCrash.exe   (needs the WebView2 Runtime; ships with Win11)
```
Or use the pipeline script:
```bash
python deploy.py            # publish -> sign (if cert_config.json present) -> zip
```

## How it works
- **Manual link box** (top bar) — type the crash-site URL and press Go. The site
  loads in the WebView2 browser.
- **Floating HUD** — a transparent, draggable, always-on-top window showing the
  suggested cashout (big), the raw prediction, the applied margin, and confidence.
- **Smart tactical engine** (`EnfejarCrash.Engine/MultiplierMath.cs`) — predicts the
  next multiplier from history (weighted mean + median + EMA + harmonic) and applies a
  volatility-aware safety margin. A read of `2.55×` → suggests `~1.90×`.
- **Data sources**: live scrape of the site (best-effort DOM scan in
  `WebViewHelpers/InjectedScript.cs`), a **Sim** toggle for a live demo feed, and a
  manual **Add** box to paste results.
- **Controls**: margin slider (5–60%), strategy (conservative / balanced /
  aggressive), configurable via `src/EnfejarCrash.App/config.json`.

## Files
- `src/EnfejarCrash.Engine/` — pure math + config + logger (no UI)
- `src/EnfejarCrash.App/` — WPF + WebView2 host, HUD window, injected scraper
- `tests/EnfejarCrash.Engine.Tests/` — xUnit tests for the tactical math
- `EnfejarCrash.sln` — solution
- `deploy.py` — publish / sign / zip pipeline

## Tuning the live scraper
The DOM scan in `InjectedScript.cs` is heuristic: it looks for text like `2.55x` and
reports the peak when the multiplier drops. If your site's markup differs, adjust the
regex / round-end heuristic there (same approach as the original bot's Debug dump). It
reads history, never the future.
