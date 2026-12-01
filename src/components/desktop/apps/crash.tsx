import { useEffect, useMemo, useRef, useState } from 'react';
import { AppHeader, Card, Segmented, Spark } from './shared';
import { clamp } from '../engine';

/* ===========================================================================
 * Crash Tactical Monitor
 * ---------------------------------------------------------------------------
 * A single, self-contained tactical engine + monitor for crash-style games.
 *
 * Philosophy (your spec): the bot does NOT try to pinpoint the exact next
 * multiplier. It predicts the next round, then suggests a *lower / earlier*
 * cashout ("عقب‌تر") so you bail out before the crash — e.g. a model that reads
 * ~2.55× will suggest ~1.90×. This is the "tactical margin" from the original
 * EnfejarCrash README, consolidated here into one script, with a smarter,
 * volatility-aware predictor and a small live monitor UI.
 *
 * NOTE: crash outcomes are random and NOT predictable. The margin is a safety
 * cushion, not a guarantee. See the warning banner in the UI.
 * ======================================================================== */

export type Strategy = 'conservative' | 'balanced' | 'aggressive';

const HORIZON = 3; // how many rounds ahead the monitor looks
const WINDOW = 40; // history samples used for prediction
const EDGE = 0.99; // 1% house edge -> realistic heavy-tailed distribution

/* ----------------------------- math helpers ----------------------------- */

function avg(a: number[]): number {
  return a.reduce((s, v) => s + v, 0) / (a.length || 1);
}

function median(a: number[]): number {
  if (!a.length) return 0;
  const s = [...a].sort((x, y) => x - y);
  const m = Math.floor(s.length / 2);
  return s.length % 2 ? s[m] : (s[m - 1] + s[m]) / 2;
}

/** Harmonic mean — robust to the long right tail of crash distributions. */
function harmonic(a: number[]): number {
  if (!a.length) return 0;
  const inv = a.reduce((s, v) => s + 1 / Math.max(v, 0.01), 0);
  return a.length / inv;
}

/** Recent values weigh more (exponential decay). */
function weightedMean(a: number[]): number {
  if (!a.length) return 0;
  let wsum = 0;
  let vsum = 0;
  a.forEach((v, i) => {
    const w = Math.pow(0.85, a.length - 1 - i);
    wsum += w;
    vsum += w * v;
  });
  return vsum / wsum;
}

function emaOf(a: number[], alpha = 0.25): number {
  if (!a.length) return 0;
  let e = a[0];
  for (let i = 1; i < a.length; i++) e = alpha * a[i] + (1 - alpha) * e;
  return e;
}

function stddev(a: number[]): number {
  if (a.length < 2) return 0;
  const m = avg(a);
  return Math.sqrt(avg(a.map((v) => (v - m) ** 2)));
}

/* ------------------------------- predictor ------------------------------ */

export interface Prediction {
  value: number; // predicted next multiplier
  confidence: number; // 0..1 (stability of recent window)
  method: Strategy;
}

export function predictNext(history: number[], strategy: Strategy): Prediction {
  const n = history.length;
  if (n === 0) return { value: 2, confidence: 0, method: strategy };

  const window = history.slice(-Math.min(n, WINDOW));
  const wmean = weightedMean(window);
  const med = median(window);
  const ema = emaOf(history);
  const hmean = harmonic(window);

  let value: number;
  if (strategy === 'conservative') value = 0.6 * hmean + 0.4 * med;
  else if (strategy === 'aggressive') value = 0.7 * wmean + 0.3 * ema;
  else value = 0.35 * wmean + 0.3 * med + 0.2 * ema + 0.15 * hmean;

  value = clamp(value, 1.01, 30);

  // confidence rises when recent rounds are consistent (bounded so crash
  // data — which is heavy-tailed — doesn't always read as "noisy")
  const cv = stddev(window) / (avg(window) || 1);
  const confidence = clamp(1 - cv / 5, 0.15, 1);

  return { value, confidence, method: strategy };
}

/* ------------------------------ tactical -------------------------------- */

export interface Tactical {
  cashout: number; // suggested, lowered cashout
  marginPct: number; // effective margin actually applied
}

/**
 * Turn a raw prediction into a *safe* cashout.
 * The base margin is user-set; an extra volatility buffer kicks in when the
 * recent window is unstable (low confidence), so it leans safer exactly when
 * the read is noisy. Result is always <= the prediction (never "عقب‌تر" past it).
 */
export function tacticalCashout(
  pred: number,
  confidence: number,
  marginPct: number,
): Tactical {
  const volAdj = clamp((1 - confidence) * 8, 0, 8);
  const margin = clamp(marginPct + volAdj, 5, 80);
  const cashout = clamp(pred * (1 - margin / 100), 1.01, pred);
  return { cashout, marginPct: margin };
}

/* --------------------------- simulated feed ----------------------------- */

/** Sample one round from a realistic crash distribution (inverse-CDF). */
function sampleCrash(): number {
  const u = Math.random();
  const x = EDGE / (1 - u);
  return clamp(Number(x.toFixed(2)), 1.0, 100);
}

function seedHistory(count = 40): number[] {
  return Array.from({ length: count }, () => sampleCrash());
}

/* ------------------------------- component ------------------------------ */

export function CrashApp() {
  const [history, setHistory] = useState<number[]>(() => seedHistory());
  const [strategy, setStrategy] = useState<Strategy>('balanced');
  const [margin, setMargin] = useState(25); // base tactical margin %
  const [auto, setAuto] = useState(true);
  const [manual, setManual] = useState('');
  const [showWarn, setShowWarn] = useState(false);
  const [updated, setUpdated] = useState<number>(() => Date.now());
  const timer = useRef<ReturnType<typeof setInterval> | null>(null);

  useEffect(() => {
    if (!auto) return;
    timer.current = setInterval(() => {
      setHistory((h) => [...h.slice(-119), sampleCrash()]);
      setUpdated(Date.now());
    }, 2200);
    return () => {
      if (timer.current) clearInterval(timer.current);
    };
  }, [auto]);

  const prediction = useMemo(() => predictNext(history, strategy), [history, strategy]);
  const tactical = useMemo(
    () => tacticalCashout(prediction.value, prediction.confidence, margin),
    [prediction, margin],
  );

  // a few rounds ahead: re-predict each step using the previous estimate
  const forecast = useMemo(() => {
    const out: { step: number; cashout: number; conf: number; pred: number }[] = [];
    let sim = history;
    for (let k = 1; k <= HORIZON; k++) {
      const p = predictNext(sim, strategy);
      const t = tacticalCashout(p.value, p.confidence, margin);
      out.push({ step: k, cashout: t.cashout, conf: p.confidence, pred: p.value });
      sim = [...sim, p.value];
    }
    return out;
  }, [history, strategy, margin]);

  const visible = history.slice(-24);
  const maxScale = Math.max(...visible, tactical.cashout, 4);
  const barH = (v: number) =>
    clamp((Math.log(v + 1) / Math.log(maxScale + 1)) * 100, 4, 100);
  const basePct =
    (1 - Math.log(tactical.cashout + 1) / Math.log(maxScale + 1)) * 100;

  const addRound = (v: number) => {
    if (!Number.isFinite(v) || v <= 0) return;
    setHistory((h) => [...h.slice(-119), clamp(Number(v.toFixed(2)), 1, 1000)]);
    setUpdated(Date.now());
  };

  const onManual = () => {
    const v = parseFloat(manual.replace(',', '.'));
    if (Number.isFinite(v)) addRound(v);
    setManual('');
  };

  const reset = () => {
    setHistory(seedHistory());
    setUpdated(Date.now());
  };

  return (
    <div className="dos-app-padding crash-wrap">
      <AppHeader
        title="Crash Tactical Monitor"
        sub="Predicts next round, then suggests a lower / earlier cashout"
        right={
          <span className={`dos-live ${auto ? '' : 'is-paused'}`}>
            <i />
            {auto ? 'live' : 'paused'} · {visible.length} shown
          </span>
        }
      />

      {/* HERO: the tactical suggestion (the "approximate number, a few rounds ahead") */}
      <div className="crash-hero">
        <div>
          <div className="lbl">Suggested cashout · next round</div>
          <div className="crash-hero-num">{tactical.cashout.toFixed(2)}×</div>
          <div className="crash-hero-sub">
            model reads <b>{prediction.value.toFixed(2)}×</b> · margin{' '}
            <b>−{tactical.marginPct.toFixed(0)}%</b> · conf{' '}
            <b>{(prediction.confidence * 100).toFixed(0)}%</b>
          </div>
        </div>
        <div style={{ textAlign: 'right' }}>
          <Spark data={history.slice(-32)} width={92} height={34} />
          <div className="crash-pill" style={{ marginTop: 8 }}>
            {strategy}
          </div>
        </div>
      </div>

      {/* KPI strip */}
      <div className="crash-kpis">
        <div className="crash-kpi">
          <small>Predicted next</small>
          <strong>{prediction.value.toFixed(2)}×</strong>
        </div>
        <div className="crash-kpi">
          <small>Base margin</small>
          <strong>{margin}%</strong>
        </div>
        <div className="crash-kpi">
          <small>Confidence</small>
          <strong>{(prediction.confidence * 100).toFixed(0)}%</strong>
        </div>
        <div className="crash-kpi">
          <small>Samples</small>
          <strong>{history.length}</strong>
        </div>
      </div>

      {/* History strip with suggestion baseline */}
      <Card className="crash-strip">
        <header>
          <strong>Recent rounds</strong>
          <span className="crash-pill">updated {timeAgo(updated)}</span>
        </header>
        <div className="crash-bars">
          {visible.map((v, i) => (
            <div
              key={i}
              className={`crash-bar ${i === visible.length - 1 ? 'is-last' : ''}`}
              style={{
                height: `${barH(v)}%`,
                opacity: v < tactical.cashout ? 0.38 : undefined,
              }}
              title={`${v.toFixed(2)}×`}
            />
          ))}
          <span className="crash-baseline-mark" style={{ bottom: `${basePct}%` }} />
        </div>
      </Card>

      {/* A few rounds ahead */}
      <div className="crash-forecast">
        {forecast.map((f) => (
          <div className="crash-chip" key={f.step}>
            <small>Round +{f.step} (est.)</small>
            <strong>{f.cashout.toFixed(2)}×</strong>
            <div className="conf">
              <i style={{ width: `${f.conf * 100}%` }} />
            </div>
          </div>
        ))}
      </div>

      {/* Controls */}
      <Card className="crash-controls">
        <Segmented
          value={strategy}
          options={['conservative', 'balanced', 'aggressive']}
          onChange={(v) => setStrategy(v as Strategy)}
        />
        <label>
          Tactical margin
          <input
            className="crash-slider"
            type="range"
            min={5}
            max={60}
            value={margin}
            onChange={(e) => setMargin(Number(e.target.value))}
          />
          <span>{margin}%</span>
        </label>
        <label className="crash-toggle-wrap">
          <span
            className={`crash-toggle ${auto ? 'on' : ''}`}
            onClick={() => setAuto((a) => !a)}
          >
            <i /> Auto-simulate
          </span>
        </label>
        <button className="crash-btn primary" onClick={() => addRound(sampleCrash())}>
          + Simulate round
        </button>
        <span style={{ display: 'inline-flex', gap: 6 }}>
          <input
            className="crash-num"
            type="text"
            inputMode="decimal"
            placeholder="e.g. 2.55"
            value={manual}
            onChange={(e) => setManual(e.target.value)}
            onKeyDown={(e) => e.key === 'Enter' && onManual()}
          />
          <button className="crash-btn" onClick={onManual}>
            Add
          </button>
        </span>
        <button className="crash-btn" onClick={reset}>
          Reset
        </button>
      </Card>

      <button className="crash-link" onClick={() => setShowWarn((w) => !w)}>
        {showWarn ? 'Hide' : 'Show'} responsible-use warning
      </button>
      {showWarn && (
        <div className="crash-warn">
          <b>⚠ This is a tactical cushion, not a prediction.</b> Crash outcomes are
          random and cannot be forecast reliably — the margin only reduces how much
          you ride before bailing. It does <b>not</b> guarantee a win. Never stake
          money you cannot afford to lose, and check whether gambling is legal in
          your jurisdiction. (ربات عدد رو دقیق پیش‌بینی نمی‌کند، فقط پیشنهاد امن‌تر می‌دهد.)
        </div>
      )}
    </div>
  );
}

function timeAgo(ts: number): string {
  const s = Math.max(0, Math.round((Date.now() - ts) / 1000));
  if (s < 2) return 'now';
  if (s < 60) return `${s}s ago`;
  return `${Math.round(s / 60)}m ago`;
}
