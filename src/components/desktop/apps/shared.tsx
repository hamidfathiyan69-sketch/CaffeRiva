import type { CSSProperties, ReactNode } from 'react';
import { cn } from '@/lib/utils';
export function Card({
  children,
  className,
  style,
}: {
  children: ReactNode;
  className?: string;
  style?: CSSProperties;
}) {
  return (
    <div className={cn('dos-card', className)} style={style}>
      {children}
    </div>
  );
}
export function AppHeader({
  title,
  sub,
  right,
}: {
  title: string;
  sub?: string;
  right?: ReactNode;
}) {
  return (
    <header className="dos-app-header">
      <div>
        <h1>{title}</h1>
        {sub && <p>{sub}</p>}
      </div>
      {right}
    </header>
  );
}
export function Segmented({
  value,
  options,
  onChange,
}: {
  value: string;
  options: string[];
  onChange: (value: string) => void;
}) {
  return (
    <div className="dos-segmented">
      {options.map((option) => (
        <button
          type="button"
          key={option}
          aria-pressed={value === option}
          onClick={() => onChange(option)}
        >
          {option}
        </button>
      ))}
    </div>
  );
}
export function Spark({
  data,
  width = 65,
  height = 26,
}: {
  data: number[];
  width?: number;
  height?: number;
}) {
  const min = Math.min(...data),
    max = Math.max(...data);
  return (
    <svg width={width} height={height} aria-hidden="true">
      <polyline
        points={data
          .map(
            (v, i) =>
              `${(i / Math.max(1, data.length - 1)) * width},${height - 2 - ((v - min) / (max - min || 1)) * (height - 4)}`,
          )
          .join(' ')}
        fill="none"
        stroke="var(--acc)"
        strokeWidth="1.6"
        strokeLinejoin="round"
      />
    </svg>
  );
}
