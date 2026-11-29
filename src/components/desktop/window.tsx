import { useEffect, useRef, type PointerEvent as ReactPointerEvent } from 'react';
import { Minus, Square, Copy, X } from 'lucide-react';
import type { Bounds, DesktopApp, DesktopWindow, Rect, Snap } from './types';
import { clamp, geometry } from './engine';
import { AppIcon } from './visuals';
import { AppBody } from './apps';

type Props = {
  win: DesktopWindow;
  app: DesktopApp;
  bounds: Bounds;
  focused: boolean;
  onFocus: () => void;
  onMin: () => void;
  onMax: () => void;
  onClose: () => void;
  onCommit: (patch: Partial<Rect & Pick<DesktopWindow, 'max' | 'snap'>>) => void;
  setSnap: (snap: Snap) => void;
};
export function DesktopWindowView({
  win,
  app,
  bounds,
  focused,
  onFocus,
  onMin,
  onMax,
  onClose,
  onCommit,
  setSnap,
}: Props) {
  const ref = useRef<HTMLDivElement>(null);
  const cleanup = useRef<(() => void) | null>(null);
  const rect = geometry(win, bounds);
  const mobile = bounds.w < 640;
  const tiled = win.max || !!win.snap || mobile;
  useEffect(() => () => cleanup.current?.(), []);
  function track(move: (event: PointerEvent) => void, finish: () => void) {
    cleanup.current?.();
    const up = () => {
      remove();
      finish();
    };
    const remove = () => {
      window.removeEventListener('pointermove', move);
      window.removeEventListener('pointerup', up);
      window.removeEventListener('pointercancel', up);
      cleanup.current = null;
    };
    window.addEventListener('pointermove', move);
    window.addEventListener('pointerup', up);
    window.addEventListener('pointercancel', up);
    cleanup.current = remove;
  }
  function drag(event: ReactPointerEvent) {
    if (event.button !== 0 || mobile || (event.target as HTMLElement).closest('button')) return;
    const el = ref.current,
      parent = el?.parentElement;
    if (!el || !parent) return;
    event.preventDefault();
    onFocus();
    const desk = parent.getBoundingClientRect();
    const sx = event.clientX,
      sy = event.clientY;
    let started = false,
      snap: Snap = '',
      x = rect.x,
      y = rect.y;
    let x0 = rect.x,
      y0 = rect.y;
    const width = tiled ? Math.min(win.w, bounds.w - 40) : rect.w;
    const height = tiled ? Math.min(win.h, bounds.h - 40) : rect.h;
    track(
      (ev) => {
        const dx = ev.clientX - sx,
          dy = ev.clientY - sy;
        if (!started) {
          if (Math.abs(dx) + Math.abs(dy) < 4) return;
          started = true;
          el.dataset.moving = 'true';
          if (tiled) {
            x0 = sx - desk.left - ((sx - desk.left - rect.x) / rect.w) * width;
            y0 = 0;
          }
        }
        x = Math.round(clamp(x0 + dx, 0, bounds.w - width));
        y = Math.round(clamp(y0 + dy, 0, bounds.h - 40));
        Object.assign(el.style, {
          left: `${x}px`,
          top: `${y}px`,
          width: `${width}px`,
          height: `${height}px`,
          borderRadius: '8px',
        });
        const px = ev.clientX - desk.left,
          py = ev.clientY - desk.top;
        snap = py <= 3 ? 'max' : px <= 5 ? 'l' : px >= bounds.w - 5 ? 'r' : '';
        setSnap(snap);
      },
      () => {
        delete el.dataset.moving;
        setSnap('');
        if (started)
          onCommit({
            x,
            y,
            w: width,
            h: height,
            max: snap === 'max',
            snap: snap === 'l' || snap === 'r' ? snap : '',
          });
      },
    );
  }
  function resize(event: ReactPointerEvent, direction: string) {
    if (event.button !== 0 || mobile) return;
    event.preventDefault();
    event.stopPropagation();
    onFocus();
    const el = ref.current;
    if (!el) return;
    el.dataset.moving = 'true';
    const sx = event.clientX,
      sy = event.clientY;
    let next = { ...rect };
    track(
      (ev) => {
        const dx = ev.clientX - sx,
          dy = ev.clientY - sy;
        next = { ...rect };
        if (direction.includes('e')) next.w = clamp(rect.w + dx, 340, bounds.w - rect.x);
        if (direction.includes('s')) next.h = clamp(rect.h + dy, 240, bounds.h - rect.y);
        if (direction.includes('w')) {
          next.w = clamp(rect.w - dx, 340, rect.x + rect.w);
          next.x = rect.x + rect.w - next.w;
        }
        if (direction.includes('n')) {
          next.h = clamp(rect.h - dy, 240, rect.y + rect.h);
          next.y = rect.y + rect.h - next.h;
        }
        Object.assign(el.style, {
          left: `${next.x}px`,
          top: `${next.y}px`,
          width: `${next.w}px`,
          height: `${next.h}px`,
        });
      },
      () => {
        delete el.dataset.moving;
        onCommit({ ...next, max: false, snap: '' });
      },
    );
  }
  return (
    <div
      ref={ref}
      role="dialog"
      aria-label={app.name}
      data-app-id={app.id}
      tabIndex={-1}
      className={`dos-window ${focused ? 'is-focused' : ''} ${tiled ? 'is-tiled' : ''}`}
      style={{
        left: rect.x,
        top: rect.y,
        width: rect.w,
        height: rect.h,
        zIndex: win.z,
        display: win.min ? 'none' : undefined,
      }}
      onPointerDownCapture={onFocus}
      onFocusCapture={onFocus}
      onKeyDown={(e) => {
        if (e.altKey && e.key === 'F4') {
          e.preventDefault();
          onClose();
        }
        if (e.altKey && e.key === 'F10') {
          e.preventDefault();
          onMax();
        }
        if (e.altKey && e.shiftKey && e.key.startsWith('Arrow')) {
          e.preventDefault();
          onCommit({
            x: clamp(
              rect.x + (e.key === 'ArrowRight' ? 20 : e.key === 'ArrowLeft' ? -20 : 0),
              0,
              bounds.w - rect.w,
            ),
            y: clamp(
              rect.y + (e.key === 'ArrowDown' ? 20 : e.key === 'ArrowUp' ? -20 : 0),
              0,
              bounds.h - 40,
            ),
            max: false,
            snap: '',
          });
        }
      }}
    >
      <header
        className="dos-titlebar"
        onPointerDown={drag}
        onDoubleClick={(e) => {
          if (!(e.target as HTMLElement).closest('button') && !mobile) onMax();
        }}
      >
        <div className="dos-window-title">
          <AppIcon app={app} size={16} />
          <span>{app.name}</span>
        </div>
        <div className="dos-caption-buttons">
          <button type="button" aria-label="Minimize" title="Minimize" onClick={onMin}>
            <Minus size={12} strokeWidth={1.2} />
          </button>
          {!mobile && (
            <button
              type="button"
              aria-label={tiled ? 'Restore' : 'Maximize'}
              title={tiled ? 'Restore' : 'Maximize'}
              onClick={onMax}
            >
              {tiled ? (
                <Copy size={11} strokeWidth={1.2} />
              ) : (
                <Square size={11} strokeWidth={1.2} />
              )}
            </button>
          )}
          <button
            type="button"
            className="dos-close"
            aria-label="Close"
            title="Close"
            onClick={onClose}
          >
            <X size={14} strokeWidth={1.2} />
          </button>
        </div>
      </header>
      <div className="dos-window-body">
        <AppBody app={app} />
      </div>
      {!tiled &&
        ['n', 's', 'e', 'w', 'ne', 'nw', 'se', 'sw'].map((direction) => (
          <div
            key={direction}
            className={`dos-resize dos-resize-${direction}`}
            onPointerDown={(e) => resize(e, direction)}
          />
        ))}
    </div>
  );
}
