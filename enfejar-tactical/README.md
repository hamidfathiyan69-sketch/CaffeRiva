# Enfejar Tactical — Windows `.exe` Crash Monitor

A **Windows executable that runs like a browser**: it has a manual URL box, opens
the crash site in a real Chromium window, and shows a **small floating, always-on-top
monitor** with the tactical number — a *lower / earlier* ("عقب‌تر") cashout suggestion
instead of a pinpoint prediction.

> Predict `2.55×` → suggest `~1.90×`. The margin is a safety cushion, **not** a
> prediction of the outcome (crash games are random). Never stake what you can't
> afford to lose.

## What it does
- **Manual link box** (top of the HUD) — type the crash-site URL and hit Go.
- **Floating HUD** — transparent, draggable, always on top. Shows the suggested
  cashout (big), the raw prediction, the applied margin, and confidence.
- **Smart tactical engine** (`tactical.js`) — predicts the next multiplier from
  history (weighted mean + median + EMA + harmonic) and applies a volatility-aware
  safety margin.
- **Data sources**: auto-scrape the live site (heuristic DOM scan), a **Sim** toggle
  for a live demo feed, and a manual **+** box to paste results.
- **Controls**: margin slider (5–60%), strategy (conservative / balanced /
  aggressive), reset.

## Build the Windows `.exe`
From this folder:

```bash
npm install
npm run pack:win
```

Output: `dist/EnfejarTactical-win32-x64/EnfejarTactical.exe`
(The packager downloads the Windows Electron build, so an internet connection is
required on first run. This was packaged from Linux — it produces a Windows binary.)

To run during development (needs Electron on your OS): `npm start`.

## Files
- `main.js` — window/process orchestration + engine state
- `tactical.js` — the tactical engine (shared, Node + browser safe)
- `hud.html` / `hud.js` / `styles.css` — the floating monitor UI
- `hud-preload.js` — HUD ↔ main bridge
- `injected.js` — best-effort multiplier scraper injected into the site

## Note on the live scraper
The DOM scan in `injected.js` is heuristic. If your site's layout differs, adjust
the regex / round-end heuristic there. It watches for text like `2.55×` and reports
the peak when the multiplier drops — the same "adapt the selectors" idea as the
original C# bot's Debug dump.
