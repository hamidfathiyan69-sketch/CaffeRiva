#!/usr/bin/env node
/**
 * tactical-crash.mjs — standalone Crash Tactical Engine (ONE file)
 * ---------------------------------------------------------------------------
 * Consolidates the EnfejarCrash tactical-margin idea into a single, runnable
 * script. It predicts the NEXT crash multiplier from history, then suggests a
 * LOWER / EARLIER cashout ("عقب‌تر") so you bail before the crash — e.g. a read
 * of ~2.55× suggests ~1.90×. This is a safety cushion, NOT a prediction of the
 * exact outcome (crash games are random).
 *
 * Usage:
 *   node tactical-crash.mjs                         # demo: 40 seeded rounds
 *   node tactical-crash.mjs --sim                   # live terminal monitor
 *   node tactical-crash.mjs --history 1.2,3.4,2.1   # your own rounds
 *   node tactical-crash.mjs --margin 25 --strategy balanced
 *
 * Options:
 *   --history "1.2,3.4,..."   comma/space separated past multipliers
 *   --margin 25               base tactical margin % (default 25)
 *   --strategy balanced       conservative | balanced | aggressive
 *   --horizon 3               how many rounds ahead to forecast
 *   --sim                     keep generating rounds live (Ctrl+C to stop)
 *   --samples 40              rounds to seed in demo / sim mode
 */

import { parseArgs } from 'node:util';

const WINDOW = 40;
const EDGE = 0.99; // 1% house edge -> realistic heavy-tailed distribution
const HORIZON_DEFAULT = 3;

/* ------------------------------- helpers -------------------------------- */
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
  let ws = 0,
    vs = 0;
  a.forEach((v, i) => {
    const w = Math.pow(0.85, a.length - 1 - i);
    ws += w;
    vs += w * v;
  });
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

/* ------------------------------- predictor ------------------------------ */
export function predictNext(history, strategy = 'balanced') {
  const n = history.length;
  if (n === 0) return { value: 2, confidence: 0, method: strategy };
  const w = history.slice(-Math.min(n, WINDOW));
  const wm = weightedMean(w);
  const md = median(w);
  const em = emaOf(history);
  const hm = harmonic(w);
  let value;
  if (strategy === 'conservative') value = 0.6 * hm + 0.4 * md;
  else if (strategy === 'aggressive') value = 0.7 * wm + 0.3 * em;
  else value = 0.35 * wm + 0.3 * md + 0.2 * em + 0.15 * hm;
  value = clamp(value, 1.01, 30);
  const cv = stddev(w) / (avg(w) || 1);
  const confidence = clamp(1 - cv / 5, 0.15, 1);
  return { value, confidence, method: strategy };
}

/** Turn a raw prediction into a safe, lowered cashout. */
export function tacticalCashout(pred, confidence, marginPct) {
  const volAdj = clamp((1 - confidence) * 8, 0, 8);
  const margin = clamp(marginPct + volAdj, 5, 80);
  const cashout = clamp(pred * (1 - margin / 100), 1.01, pred);
  return { cashout, marginPct: margin };
}

/* --------------------------- simulated feed ----------------------------- */
const sampleCrash = () => {
  const u = Math.random();
  return clamp(Number((EDGE / (1 - u)).toFixed(2)), 1, 100);
};
const seedHistory = (count = 40) => Array.from({ length: count }, () => sampleCrash());

/* ------------------------------- display -------------------------------- */
const tty = process.stdout.isTTY;
const c = (code, t) => (tty ? `\x1b[${code}m${t}\x1b[0m` : t);
const f = (x) => Number(x).toFixed(2);

function report(history, margin, strategy, horizon) {
  const pred = predictNext(history, strategy);
  const tac = tacticalCashout(pred.value, pred.confidence, margin);
  console.log(c('1;36', '\n=== Crash Tactical Engine ==='));
  console.log(`  samples      : ${history.length}`);
  console.log(`  strategy     : ${strategy}`);
  console.log(`  predicted    : ${c('1;37', f(pred.value) + 'x')}  (conf ${c('1;33', (pred.confidence * 100).toFixed(0) + '%')})`);
  console.log(
    `  ${c('1;32', 'TACTICAL => ' + f(tac.cashout) + 'x')}   margin ${c('1;33', '-' + tac.marginPct.toFixed(0) + '%')}  (base ${margin}% + vol ${c('1;33', (tac.marginPct - margin).toFixed(0) + '%')})`,
  );
  // a few rounds ahead
  let sim = history;
  const ahead = [];
  for (let k = 1; k <= horizon; k++) {
    const p = predictNext(sim, strategy);
    const t = tacticalCashout(p.value, p.confidence, margin);
    ahead.push(`+${k}: ${c('1;32', f(t.cashout) + 'x')}`);
    sim = [...sim, p.value];
  }
  console.log(`  next ${horizon} rounds (est.): ${ahead.join('   ')}`);
  return tac;
}

/* -------------------------------- main ---------------------------------- */
const { values } = parseArgs({
  args: process.argv.slice(2),
  options: {
    history: { type: 'string' },
    margin: { type: 'string', default: '25' },
    strategy: { type: 'string', default: 'balanced' },
    horizon: { type: 'string', default: String(HORIZON_DEFAULT) },
    sim: { type: 'boolean', default: false },
    samples: { type: 'string', default: '40' },
  },
  allowPositionals: true,
});

const margin = clamp(Number(values.margin) || 25, 5, 60);
const strategy = ['conservative', 'balanced', 'aggressive'].includes(values.strategy)
  ? values.strategy
  : 'balanced';
const horizon = clamp(Number(values.horizon) || HORIZON_DEFAULT, 1, 6);

let history = values.history
  ? values.history
      .split(/[\s,]+/)
      .map((x) => parseFloat(x.replace(',', '.')))
      .filter((x) => Number.isFinite(x) && x > 0)
  : seedHistory(clamp(Number(values.samples) || 40, 5, 200));

if (values.sim) {
  console.log(c('2', 'Live monitor — Ctrl+C to stop. New round every 2s.'));
  report(history, margin, strategy, horizon);
  const id = setInterval(() => {
    history = [...history.slice(-119), sampleCrash()];
    report(history, margin, strategy, horizon);
  }, 2000);
  process.on('SIGINT', () => {
    clearInterval(id);
    console.log(c('1;31', '\n⚠ Responsible use: this is a safety cushion, not a prediction. Never stake what you cannot afford to lose.'));
    process.exit(0);
  });
} else {
  report(history, margin, strategy, horizon);
  console.log(
    c('2', '\n⚠ This is a tactical cushion, not a forecast. Crash outcomes are random; the margin only bails you out earlier. Never stake money you cannot afford to lose.'),
  );
}
