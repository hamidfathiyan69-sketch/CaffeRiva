/*
 * tactical.js — the consolidated Tactical Engine (browser + Node compatible)
 * ---------------------------------------------------------------------------
 * One file, the same math used by the React monitor and the standalone CLI:
 *   - predict the NEXT crash multiplier from history
 *   - suggest a LOWER / EARLIER ("عقب‌تر") cashout via a safety margin
 * A read of ~2.55x -> suggests ~1.90x. This is a cushion, NOT a prediction.
 */
(function (root, factory) {
  if (typeof module === 'object' && module.exports) module.exports = factory();
  else root.Tactical = factory();
})(typeof self !== 'undefined' ? self : this, function () {
  const clamp = (v, a, b) => Math.max(a, Math.min(b, v));
  const avg = (a) => a.reduce((s, v) => s + v, 0) / (a.length || 1);
  const median = (a) => {
    if (!a.length) return 0;
    const s = [...a].sort((x, y) => x - y);
    const m = (s.length / 2) | 0;
    return s.length % 2 ? s[m] : (s[m - 1] + s[m]) / 2;
  };
  const harmonic = (a) => {
    if (!a.length) return 0;
    const inv = a.reduce((s, v) => s + 1 / Math.max(v, 0.01), 0);
    return a.length / inv;
  };
  const weightedMean = (a) => {
    if (!a.length) return 0;
    let ws = 0, vs = 0;
    a.forEach((v, i) => { const w = Math.pow(0.85, a.length - 1 - i); ws += w; vs += w * v; });
    return vs / ws;
  };
  const emaOf = (a, alpha = 0.25) => {
    if (!a.length) return 0;
    let e = a[0];
    for (let i = 1; i < a.length; i++) e = alpha * a[i] + (1 - alpha) * e;
    return e;
  };
  const stddev = (a) => {
    if (a.length < 2) return 0;
    const m = avg(a);
    return Math.sqrt(avg(a.map((v) => (v - m) ** 2)));
  };

  const EDGE = 0.99; // 1% house edge -> realistic heavy-tailed distribution
  function sampleCrash() {
    const u = Math.random();
    return clamp(Number((EDGE / (1 - u)).toFixed(2)), 1, 100);
  }

  function predictNext(history, strategy = 'balanced') {
    const n = history.length;
    if (n === 0) return { value: 2, confidence: 0, method: strategy };
    const w = history.slice(-40);
    const wm = weightedMean(w), md = median(w), em = emaOf(history), hm = harmonic(w);
    let value;
    if (strategy === 'conservative') value = 0.6 * hm + 0.4 * md;
    else if (strategy === 'aggressive') value = 0.7 * wm + 0.3 * em;
    else value = 0.35 * wm + 0.3 * md + 0.2 * em + 0.15 * hm;
    value = clamp(value, 1.01, 30);
    const cv = stddev(w) / (avg(w) || 1);
    const confidence = clamp(1 - cv / 5, 0.15, 1); // bounded so crash data isn't always "noisy"
    return { value, confidence, method: strategy };
  }

  function tacticalCashout(pred, confidence, marginPct) {
    const volAdj = clamp((1 - confidence) * 8, 0, 8); // uncertain -> a bit more conservative
    const margin = clamp(marginPct + volAdj, 5, 80);
    const cashout = clamp(pred * (1 - margin / 100), 1.01, pred); // always <= prediction
    return { cashout, marginPct: margin };
  }

  function forecast(history, margin, strategy, horizon) {
    const out = [];
    let sim = history;
    for (let k = 1; k <= horizon; k++) {
      const p = predictNext(sim, strategy);
      const t = tacticalCashout(p.value, p.confidence, margin);
      out.push({ step: k, cashout: t.cashout, conf: p.confidence, pred: p.value });
      sim = [...sim, p.value];
    }
    return out;
  }

  return {
    clamp, avg, median, harmonic, weightedMean, emaOf, stddev,
    sampleCrash, predictNext, tacticalCashout, forecast,
  };
});
