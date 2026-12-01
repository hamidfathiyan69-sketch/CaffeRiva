// injected.js — runs inside the crash-site window. Best-effort multiplier scraper.
// Sends each completed round to the engine via 'site:round'. If your site's DOM
// differs, tweak the regex / heuristic below (same idea as the original README's
// Debug dump). This is heuristic — it does not "read the future".
const { ipcRenderer } = require('electron');

(function () {
  if (location.protocol === 'file:' || location.href.startsWith('about:')) return;

  let last = 0;
  const re = /(\d{1,3}(?:\.\d{1,2})?)\s*[x×]/g;

  function scan() {
    const found = [];
    const els = document.querySelectorAll('body *');
    for (const el of els) {
      if (el.children.length === 0) {
        const t = (el.textContent || '').trim();
        let m;
        re.lastIndex = 0;
        while ((m = re.exec(t))) {
          const v = parseFloat(m[1]);
          if (v >= 1 && v <= 1000) found.push(v);
        }
      }
    }
    if (found.length) {
      const cur = Math.max(...found);
      // a round ends when the live multiplier drops sharply -> report the peak
      if (last && cur < last * 0.5) ipcRenderer.send('site:round', last);
      last = cur;
    }
  }

  setInterval(scan, 700);
})();
