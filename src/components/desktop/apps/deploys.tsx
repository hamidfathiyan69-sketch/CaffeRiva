import { useEffect, useRef, useState } from 'react';
import { Check, LoaderCircle, Rocket } from 'lucide-react';
import { AppHeader, Card } from './shared';
import { useDesktop } from '../context';
import { useTimers } from '../hooks';
const STEPS = ['Install dependencies', 'Typecheck', 'Run 212 tests', 'Build', 'Deploy to edge'];
const LOGS = [
  ['resolving 1,284 packages', 'linked in 4.1s'],
  ['tsc --noEmit', '0 errors'],
  ['✓ api (88)', '✓ web (97)', '✓ agents (27)'],
  ['vite build', 'dist/assets 412 kB → 118 kB gzip'],
  ['uploading to 32 regions', 'warming caches', 'health check 200 OK'],
];
export function DeploysApp() {
  const { notify } = useDesktop();
  const { later } = useTimers();
  const [step, setStep] = useState(-1),
    [version, setVersion] = useState(1);
  const [logs, setLogs] = useState<string[]>([]);
  const logRef = useRef<HTMLDivElement>(null);
  const running = step >= 0 && step < STEPS.length;
  useEffect(() => {
    const el = logRef.current;
    if (el) el.scrollTop = el.scrollHeight;
  }, [logs]);
  function run() {
    if (running) return;
    setLogs(['[demo] Starting a simulated deployment. No code is published.']);
    setStep(0);
    function next(index: number) {
      LOGS[index].forEach((line, i) =>
        later(
          () => setLogs((log) => [...log, `[${STEPS[index].split(' ')[0].toLowerCase()}] ${line}`]),
          200 + i * 300,
        ),
      );
      later(
        () => {
          setStep(index + 1);
          if (index + 1 < STEPS.length) next(index + 1);
          else {
            setVersion((v) => v + 1);
            setLogs((log) => [...log, '✓ Demo deployment complete.']);
            notify({
              title: 'Demo deployment complete',
              body: `v2.4.${version + 1} · simulated across 32 regions`,
              app: 'deploys',
            });
          }
        },
        600 + LOGS[index].length * 300,
      );
    }
    next(0);
  }
  return (
    <div className="dos-app-padding dos-deploys">
      <AppHeader
        title="Production"
        sub={`main · v2.4.${version} · demo environment`}
        right={
          <button type="button" className="dos-primary" disabled={running} onClick={run}>
            {running ? <LoaderCircle className="dos-spin" size={14} /> : <Rocket size={14} />}
            {running ? 'Deploying…' : 'Deploy'}
          </button>
        }
      />
      <Card className="dos-build-steps">
        {STEPS.map((label, i) => (
          <div key={label}>
            <span className={step > i ? 'is-done' : step === i ? 'is-running' : ''}>
              {step > i ? (
                <Check size={12} />
              ) : step === i ? (
                <LoaderCircle className="dos-spin" size={12} />
              ) : (
                <i />
              )}
            </span>
            <strong>{label}</strong>
            <small>{step > i ? `${6 + i * 2}s` : ''}</small>
          </div>
        ))}
      </Card>
      <div className="dos-build-log" ref={logRef} role="log" aria-label="Demo build log">
        {logs.length ? (
          logs.map((line, i) => <div key={i}>{line}</div>)
        ) : (
          <span>Press Deploy to simulate shipping main to production.</span>
        )}
      </div>
    </div>
  );
}
