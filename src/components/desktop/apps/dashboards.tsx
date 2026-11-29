import { useEffect, useId, useState } from 'react';
import { AppHeader, Card, Segmented, Spark } from './shared';
import { Avatar } from '../visuals';
import { clamp } from '../engine';

const basePoints = Array.from(
  { length: 48 },
  (_, i) => 610 + Math.sin(i * 0.52) * 80 + Math.cos(i * 0.21) * 65 + i * 3,
);
export function AnalyticsApp() {
  const [points, setPoints] = useState(basePoints);
  const [live, setLive] = useState(1284);
  const [range, setRange] = useState('24h');
  const uid = useId().replace(/:/g, '');
  useEffect(() => {
    const timer = setInterval(() => {
      setPoints((p) => [
        ...p.slice(1),
        clamp(p[p.length - 1] + (Math.random() - 0.46) * 95, 380, 1000),
      ]);
      setLive((v) => Math.round(clamp(v + (Math.random() - 0.48) * 60, 900, 1800)));
    }, 1600);
    return () => clearInterval(timer);
  }, []);
  const visible =
    range === '1h'
      ? points.slice(-16)
      : range === '7d'
        ? [...points].reverse()
        : range === '30d'
          ? points.map((v, i) => v * 0.75 + i * 4)
          : points;
  const path = visible
    .map(
      (v, i) =>
        `${i ? 'L' : 'M'}${((i / (visible.length - 1)) * 600).toFixed(1)} ${(170 - ((v - 300) / 750) * 170).toFixed(1)}`,
    )
    .join(' ');
  const metrics = [
    ['Visitors', '48.2k', '+12.4%'],
    ['Conversion', '3.84%', '+0.6%'],
    ['Avg. session', '4m 12s', '−8s'],
    ['Bounce', '38.1%', '−2.1%'],
  ];
  return (
    <div className="dos-app-padding">
      <AppHeader
        title="Overview"
        sub={`Last ${range === '1h' ? 'hour' : range === '7d' ? '7 days' : range === '30d' ? '30 days' : '24 hours'} · all properties`}
        right={
          <span className="dos-live">
            <i />
            {live.toLocaleString()} live
          </span>
        }
      />
      <div className="dos-kpi-grid">
        {metrics.map(([label, value, delta], i) => (
          <Card key={label} className="dos-kpi">
            <small>{label}</small>
            <div>
              <strong>{value}</strong>
              <Spark data={points.slice(i * 4, i * 4 + 16)} width={54} />
            </div>
            <span className={i === 2 ? 'is-negative' : 'is-positive'}>{delta}</span>
          </Card>
        ))}
      </div>
      <Card className="dos-chart">
        <header>
          <strong>Sessions</strong>
          <Segmented value={range} options={['1h', '24h', '7d', '30d']} onChange={setRange} />
        </header>
        <svg
          viewBox="0 0 600 170"
          preserveAspectRatio="none"
          role="img"
          aria-label={`Sessions over ${range}`}
        >
          <defs>
            <linearGradient id={uid} x1="0" y1="0" x2="0" y2="1">
              <stop stopColor="var(--acc)" stopOpacity=".3" />
              <stop offset="1" stopColor="var(--acc)" stopOpacity="0" />
            </linearGradient>
          </defs>
          {[0.25, 0.5, 0.75].map((f) => (
            <line key={f} x1="0" x2="600" y1={170 * f} y2={170 * f} stroke="var(--bd)" />
          ))}
          <path d={`${path} L600 170 L0 170Z`} fill={`url(#${uid})`} />
          <path
            d={path}
            fill="none"
            stroke="var(--acc)"
            strokeWidth="2"
            vectorEffect="non-scaling-stroke"
          />
        </svg>
        <footer>
          <span>00:00</span>
          <span>06:00</span>
          <span>12:00</span>
          <span>18:00</span>
          <span>Now</span>
        </footer>
      </Card>
      <Card className="dos-table">
        {[
          ['/pricing', '12,480', '4.9%'],
          ['/docs/quickstart', '9,214', '2.1%'],
          ['/changelog', '6,032', '1.4%'],
          ['/blog/agents-in-prod', '4,880', '3.2%'],
        ].map(([page, visits, conversion]) => (
          <div key={page}>
            <span className="font-mono">{page}</span>
            <span>{visits}</span>
            <span>{conversion}</span>
          </div>
        ))}
      </Card>
    </div>
  );
}
export function RevenueApp() {
  const bars = [42, 46, 45, 51, 55, 58, 61, 63, 68, 72, 79, 84];
  return (
    <div className="dos-app-padding">
      <AppHeader title="Revenue" sub="Monthly recurring revenue · demo data" />
      <div className="dos-revenue-top">
        <Card className="dos-revenue-total">
          <small>MRR</small>
          <div className="dos-mrr">
            $84,230 <span className="is-positive">+6.2%</span>
          </div>
          <div className="dos-bars">
            {bars.map((value, i) => (
              <div key={i}>
                <i style={{ height: `${value}px`, opacity: i === 11 ? 1 : 0.4 }} />
                <span>{['D', 'J', 'F', 'M', 'A', 'M', 'J', 'J', 'A', 'S', 'O', 'N'][i]}</span>
              </div>
            ))}
          </div>
        </Card>
        <Card className="dos-plan-card">
          <div className="dos-donut">
            <div>
              <strong>1,284</strong>
              <small>subscribers</small>
            </div>
          </div>
          <div className="dos-plan-legend">
            <span>
              <i />
              Pro
            </span>
            <span>
              <i />
              Team
            </span>
            <span>
              <i />
              Starter
            </span>
          </div>
        </Card>
      </div>
      <Card className="dos-payments">
        {[
          ['Northwind Labs', 'Pro · annual', '+$4,800'],
          ['Lumen AI', 'Team · monthly', '+$1,190'],
          ['Orbital Foods', 'Upgrade to Pro', '+$640'],
          ['Kite & Co', 'Refund', '−$89'],
        ].map(([name, plan, amount]) => (
          <div key={name}>
            <Avatar name={name} size={28} />
            <span>
              <strong>{name}</strong>
              <small>{plan}</small>
            </span>
            <b className={amount.startsWith('+') ? 'is-positive' : ''}>{amount}</b>
          </div>
        ))}
      </Card>
    </div>
  );
}
