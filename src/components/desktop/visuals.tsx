import {
  BarChart3,
  Sparkles,
  CircleDollarSign,
  Inbox,
  Rocket,
  SquareTerminal,
  Sun,
  Folder,
  MessagesSquare,
  Database,
} from 'lucide-react';
import { useId } from 'react';
import type { DesktopApp, DesktopGlyph } from './types';
const glyphs = {
  chart: BarChart3,
  spark: Sparkles,
  coin: CircleDollarSign,
  inbox: Inbox,
  rocket: Rocket,
  terminal: SquareTerminal,
  gear: Sun,
  folder: Folder,
  chat: MessagesSquare,
  db: Database,
};
export function Glyph({ name, size = 16 }: { name: DesktopGlyph; size?: number }) {
  const Icon = glyphs[name];
  return <Icon size={size} strokeWidth={1.9} aria-hidden="true" />;
}
export function AppIcon({ app, size = 32 }: { app: DesktopApp; size?: number }) {
  const hue = app.hue ?? 214;
  return (
    <span
      className="dos-app-icon"
      style={{
        width: size,
        height: size,
        borderRadius: size * 0.26,
        background: `linear-gradient(150deg,hsl(${hue} 95% 72%),hsl(${hue + 14} 88% 52%) 55%,hsl(${hue + 28} 85% 40%))`,
        boxShadow: `inset 0 1px 0 #ffffff73,inset 0 -1px 2px #0003,0 3px 8px hsl(${hue} 80% 30% / .3)`,
      }}
    >
      <span className="dos-icon-sheen" />
      <span className="relative">
        {app.icon ?? <Glyph name={app.glyph ?? 'folder'} size={Math.round(size * 0.58)} />}
      </span>
    </span>
  );
}
export function StartGlyph() {
  return (
    <span className="dos-start-glyph" aria-hidden="true">
      <i />
      <i />
    </span>
  );
}
export function Avatar({ name, size = 32 }: { name: string; size?: number }) {
  const hue = [...name].reduce((h, c) => (h * 31 + c.charCodeAt(0)) % 360, 0);
  return (
    <span
      className="dos-avatar"
      style={{
        width: size,
        height: size,
        fontSize: size * 0.36,
        background: `linear-gradient(135deg,hsl(${hue} 70% 60%),hsl(${hue + 40} 70% 45%))`,
      }}
    >
      {name
        .trim()
        .split(/\s+/)
        .map((p) => p[0])
        .join('')
        .slice(0, 2)
        .toUpperCase() || '?'}
    </span>
  );
}
export function Wallpaper({
  index,
  dark,
  mini = false,
}: {
  index: number;
  dark: boolean;
  mini?: boolean;
}) {
  const uid = useId().replace(/:/g, '');
  const i = ((index % 4) + 4) % 4;
  return (
    <div aria-hidden="true" className={`dos-wallpaper dos-wallpaper-${i} ${dark ? 'is-dark' : ''}`}>
      {i === 0 && (
        <>
          <svg viewBox="0 0 1600 1000" preserveAspectRatio="xMidYMid slice">
            <defs>
              {['#3b82f6', '#6366f1', '#0ea5e9', '#2563eb'].map((color, k) => (
                <linearGradient key={color} id={`${uid}-pet${k}`} x1="0" y1="0" x2="1" y2="1">
                  <stop offset="0" stopColor={color} stopOpacity=".95" />
                  <stop
                    offset="1"
                    stopColor={['#1e3a8a', '#312e81', '#075985', '#1e40af'][k]}
                    stopOpacity=".55"
                  />
                </linearGradient>
              ))}
              <filter id={`${uid}-soft`}>
                <feGaussianBlur stdDeviation={mini ? 1 : 3} />
              </filter>
            </defs>
            <g transform="translate(800 560)" filter={`url(#${uid}-soft)`}>
              {Array.from({ length: 9 }, (_, k) => (
                <path
                  key={k}
                  d="M0 0 C120 -60 260 -40 360 30 C260 60 120 70 0 0Z"
                  transform={`rotate(${-160 + k * 40}) scale(${1.25 - (k % 3) * 0.12})`}
                  fill={`url(#${uid}-pet${k % 4})`}
                  opacity=".78"
                  style={{ mixBlendMode: dark ? 'screen' : 'multiply' }}
                />
              ))}
            </g>
          </svg>
          <div className="dos-bloom-glow" />
        </>
      )}
      {i === 1 && (
        <>
          <i />
          <i />
          <i />
          <svg viewBox="0 0 1600 1000" preserveAspectRatio="none">
            {Array.from({ length: 14 }, (_, k) => (
              <path
                key={k}
                d={`M-50 ${520 + k * 14} C400 ${300 + k * 22},900 ${780 - k * 10},1650 ${420 + k * 18}`}
                fill="none"
                stroke="#a5b4fc"
                opacity={0.08 + k * 0.01}
              />
            ))}
          </svg>
        </>
      )}
      {i === 2 && (
        <svg viewBox="0 0 1600 1000" preserveAspectRatio="none">
          <circle cx="1080" cy="240" r="90" fill="#ffd38a" opacity=".7" />
          <path
            d="M0 560 C300 470 560 520 820 470 S1300 400 1600 470 V1000 H0Z"
            fill={dark ? '#6b3216' : '#f9c48f'}
          />
          <path
            d="M0 660 C260 600 520 690 860 610 S1360 560 1600 620 V1000 H0Z"
            fill={dark ? '#a14d1d' : '#ee9b5c'}
          />
          <path
            d="M0 790 C380 700 700 820 1040 740 S1460 720 1600 760 V1000 H0Z"
            fill={dark ? '#d97a35' : '#d4713a'}
          />
        </svg>
      )}
    </div>
  );
}
