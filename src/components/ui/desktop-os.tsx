'use client';

import {
  useCallback,
  useEffect,
  useMemo,
  useReducer,
  useRef,
  useState,
  type CSSProperties,
  type PointerEvent as ReactPointerEvent,
} from 'react';
import {
  BatteryFull,
  Bell,
  ChevronUp,
  Moon,
  Search,
  Volume2,
  Wifi,
  WifiOff,
  X,
} from 'lucide-react';
import { cn } from '@/lib/utils';
import { DESKTOP_APPS } from '../desktop/config';
import { DesktopProvider } from '../desktop/context';
import { useClock, useTimers } from '../desktop/hooks';
import {
  clamp,
  geometry,
  initialWindowState,
  TASKBAR_HEIGHT,
  windowReducer,
} from '../desktop/engine';
import { AppIcon, Avatar, StartGlyph, Wallpaper } from '../desktop/visuals';
import { DesktopWindowView } from '../desktop/window';
import { WindowPreview } from '../desktop/preview';
import {
  CalendarFlyout,
  QuickSettings,
  StartMenu,
  type Flyout,
  type QuickState,
} from '../desktop/panels';
import type { DesktopNotice, DesktopOSProps, DesktopSettings, Rect, Snap } from '../desktop/types';
import '../desktop/desktop.css';

export type {
  DesktopApp,
  DesktopGlyph,
  DesktopUser,
  DesktopSettings,
  DesktopContext,
  DesktopNotice,
  DesktopOSProps,
} from '../desktop/types';
export { DESKTOP_APPS, AppIcon };
export { useDesktop } from '../desktop/context';
const DEFAULT_USER = { name: 'Mouse', email: 'mouse@acme.dev' };
const DEFAULT_OPEN = ['analytics'];

export function DesktopOS({
  apps = DESKTOP_APPS,
  user = DEFAULT_USER,
  defaultOpen = DEFAULT_OPEN,
  wallpaper = 0,
  accent = 214,
  mode = 'system',
  align = 'center',
  product = 'Acme Cloud',
  className,
  style,
}: DesktopOSProps) {
  const rootRef = useRef<HTMLDivElement>(null),
    deskRef = useRef<HTMLDivElement>(null);
  const [size, setSize] = useState({ w: 0, h: 0 });
  const [state, dispatch] = useReducer(windowReducer, initialWindowState);
  const [settings, setSettingsState] = useState<DesktopSettings>({
    wallpaper,
    accent,
    mode,
    align,
  });
  const setSettings = useCallback(
    (patch: Partial<DesktopSettings>) => setSettingsState((s) => ({ ...s, ...patch })),
    [],
  );
  const [systemDark, setSystemDark] = useState(
    () =>
      typeof window !== 'undefined' && window.matchMedia('(prefers-color-scheme: dark)').matches,
  );
  const [fly, setFly] = useState<Flyout>(''),
    [query, setQuery] = useState('');
  const [recent, setRecent] = useState<string[]>([]),
    [selected, setSelected] = useState<string[]>([]);
  const [band, setBand] = useState<Rect | null>(null),
    [menu, setMenu] = useState<{ x: number; y: number } | null>(null);
  const [snap, setSnap] = useState<Snap>('');
  const [notes, setNotes] = useState<DesktopNotice[]>([]),
    [toasts, setToasts] = useState<DesktopNotice[]>([]);
  const [qs, setQs] = useState<QuickState>({
    wifi: true,
    bt: true,
    focus: false,
    night: false,
    air: false,
    bright: 100,
    vol: 64,
  });
  const [locked, setLocked] = useState(false),
    [unlocking, setUnlocking] = useState(false);
  const [hover, setHover] = useState<{ id: string; left: number } | null>(null);
  const hoverTimer = useRef<ReturnType<typeof setTimeout>>();
  const iconRefs = useRef(new Map<string, HTMLButtonElement>());
  const taskRefs = useRef(new Map<string, HTMLButtonElement>());
  const selectionCleanup = useRef<(() => void) | null>(null);
  const focusMode = useRef(qs.focus);
  focusMode.current = qs.focus;
  const noteId = useRef(0),
    booted = useRef(false);
  const animations = useRef(new Set<Animation>());
  const { later } = useTimers();
  const now = useClock();
  const dark = settings.mode === 'dark' || (settings.mode === 'system' && systemDark);
  const bounds = useMemo(() => ({ w: size.w, h: Math.max(0, size.h - TASKBAR_HEIGHT) }), [size]);
  const boundsRef = useRef(bounds);
  boundsRef.current = bounds;
  const mobile = size.w < 640;
  const animateWindow = useCallback((id: string, reverse = false, done?: () => void) => {
    const element = rootRef.current?.querySelector<HTMLElement>(
      `[data-app-id="${CSS.escape(id)}"]`,
    );
    const icon = taskRefs.current.get(id);
    if (
      !element ||
      !icon ||
      !element.animate ||
      window.matchMedia('(prefers-reduced-motion: reduce)').matches
    ) {
      done?.();
      return;
    }
    const a = element.getBoundingClientRect(),
      b = icon.getBoundingClientRect();
    const frames = [
      { transform: 'none', opacity: 1 },
      {
        transform: `translate(${b.left + b.width / 2 - a.left - a.width / 2}px,${b.top + b.height / 2 - a.top - a.height / 2}px) scale(.08)`,
        opacity: 0,
      },
    ];
    const animation = element.animate(reverse ? [...frames].reverse() : frames, {
      duration: 260,
      easing: 'cubic-bezier(.3,.7,.1,1)',
    });
    animations.current.add(animation);
    animation.onfinish = () => {
      animations.current.delete(animation);
      done?.();
    };
  }, []);
  const minimize = (id: string) =>
    animateWindow(id, false, () => dispatch({ type: 'minimize', id }));
  const open = useCallback(
    (id: string) => {
      const app = apps.find((a) => a.id === id);
      if (!app) return;
      const element = rootRef.current?.querySelector<HTMLElement>(
        `[data-app-id="${CSS.escape(id)}"]`,
      );
      const restoring = element?.style.display === 'none';
      dispatch({ type: 'open', app, bounds: boundsRef.current });
      if (restoring) requestAnimationFrame(() => animateWindow(id, true));
      setFly('');
      setHover(null);
      setMenu(null);
      setRecent((ids) => [id, ...ids.filter((value) => value !== id)].slice(0, 6));
    },
    [apps, animateWindow],
  );
  const close = useCallback((id: string) => {
    dispatch({ type: 'close', id });
    setHover(null);
  }, []);
  const notify = useCallback(
    (notice: { title: string; body?: string; app?: string }) => {
      const note = { ...notice, id: ++noteId.current, t: Date.now() };
      setNotes((ns) => [note, ...ns].slice(0, 20));
      if (!focusMode.current) {
        setToasts((ts) => [...ts, note].slice(-3));
        later(() => setToasts((ts) => ts.filter((t) => t.id !== note.id)), 5200);
      }
    },
    [later],
  );
  useEffect(() => {
    const el = rootRef.current;
    if (!el) return;
    const observer = new ResizeObserver(() => {
      const { width, height } = el.getBoundingClientRect();
      setSize({ w: Math.round(width), h: Math.round(height) });
    });
    observer.observe(el);
    const media = window.matchMedia('(prefers-color-scheme: dark)');
    const update = () => setSystemDark(media.matches || !!el.closest('.dark'));
    update();
    media.addEventListener('change', update);
    const mutation = new MutationObserver(update);
    mutation.observe(document.documentElement, { attributes: true, attributeFilter: ['class'] });
    mutation.observe(document.body, { attributes: true, attributeFilter: ['class'] });
    return () => {
      observer.disconnect();
      mutation.disconnect();
      media.removeEventListener('change', update);
    };
  }, []);
  useEffect(() => {
    if (size.w === 0 || booted.current) return;
    booted.current = true;
    defaultOpen.forEach(open);
  }, [size.w, defaultOpen, open]);
  useEffect(
    () => () => {
      clearTimeout(hoverTimer.current);
      selectionCleanup.current?.();
      animations.current.forEach((animation) => animation.cancel());
    },
    [],
  );
  useEffect(() => {
    const children = [...(rootRef.current?.children ?? [])].filter(
      (el) => !el.classList.contains('dos-lock-screen'),
    );
    const previous = children.map((el) => ({ el, hidden: el.getAttribute('aria-hidden') }));
    if (locked)
      children.forEach((el) => {
        el.setAttribute('inert', '');
        el.setAttribute('aria-hidden', 'true');
      });
    return () => {
      previous.forEach(({ el, hidden }) => {
        el.removeAttribute('inert');
        if (hidden === null) el.removeAttribute('aria-hidden');
        else el.setAttribute('aria-hidden', hidden);
      });
    };
  }, [locked]);
  const ctx = useMemo(
    () => ({ open, close, notify, settings, setSettings, user, apps, dark, product }),
    [open, close, notify, settings, setSettings, user, apps, dark, product],
  );
  const pinned = apps.filter(
    (app) => app.pinned !== false || state.windows.some((win) => win.id === app.id),
  );
  const capacity = Math.max(
    1,
    Math.floor((size.w - (mobile ? 174 : size.w > 1000 ? 570 : 250)) / 43),
  );
  const taskbarApps =
    pinned.length <= capacity
      ? pinned
      : [...pinned]
          .sort(
            (a, b) =>
              Number(state.windows.some((w) => w.id === b.id)) -
              Number(state.windows.some((w) => w.id === a.id)),
          )
          .slice(0, capacity)
          .sort((a, b) => pinned.indexOf(a) - pinned.indexOf(b));
  function taskbarClick(id: string) {
    const win = state.windows.find((w) => w.id === id);
    setHover(null);
    if (win && !win.min && state.focus === id) minimize(id);
    else open(id);
  }
  function toggleFly(next: Flyout) {
    setHover(null);
    setMenu(null);
    setFly((value) => (value === next ? '' : next));
  }
  function selectDesktop(event: ReactPointerEvent<HTMLDivElement>) {
    if (event.target !== event.currentTarget || event.button !== 0) return;
    setSelected([]);
    setFly('');
    setMenu(null);
    const area = event.currentTarget.getBoundingClientRect();
    const x0 = event.clientX - area.left,
      y0 = event.clientY - area.top;
    const move = (ev: PointerEvent) => {
      const x1 = clamp(ev.clientX - area.left, 0, area.width),
        y1 = clamp(ev.clientY - area.top, 0, area.height);
      const rect = {
        x: Math.min(x0, x1),
        y: Math.min(y0, y1),
        w: Math.abs(x1 - x0),
        h: Math.abs(y1 - y0),
      };
      setBand(rect);
      const ids: string[] = [];
      iconRefs.current.forEach((el, id) => {
        const r = el.getBoundingClientRect(),
          x = r.left - area.left,
          y = r.top - area.top;
        if (
          x < rect.x + rect.w &&
          x + r.width > rect.x &&
          y < rect.y + rect.h &&
          y + r.height > rect.y
        )
          ids.push(id);
      });
      setSelected(ids);
    };
    const up = () => {
      setBand(null);
      window.removeEventListener('pointermove', move);
      window.removeEventListener('pointerup', up);
      window.removeEventListener('pointercancel', up);
      selectionCleanup.current = null;
    };
    selectionCleanup.current?.();
    selectionCleanup.current = up;
    window.addEventListener('pointermove', move);
    window.addEventListener('pointerup', up);
    window.addEventListener('pointercancel', up);
  }
  function enterTaskbar(id: string) {
    clearTimeout(hoverTimer.current);
    if (mobile || !state.windows.some((w) => w.id === id)) return;
    hoverTimer.current = setTimeout(() => {
      const icon = taskRefs.current.get(id),
        root = rootRef.current;
      if (icon && root) {
        const ir = icon.getBoundingClientRect(),
          rr = root.getBoundingClientRect();
        setHover({ id, left: clamp(ir.left - rr.left + ir.width / 2 - 120, 8, rr.width - 248) });
      }
    }, 450);
  }
  function leaveTaskbar() {
    clearTimeout(hoverTimer.current);
    hoverTimer.current = setTimeout(() => setHover(null), 180);
  }
  const hoveredApp = apps.find((a) => a.id === hover?.id),
    hoveredWin = state.windows.find((w) => w.id === hover?.id);
  return (
    <DesktopProvider.Provider value={ctx}>
      <div
        ref={rootRef}
        className={cn(
          'dos relative isolate h-[720px] w-full select-none overflow-hidden rounded-2xl text-[13px] antialiased',
          className,
        )}
        data-dark={dark ? '1' : '0'}
        style={{ '--acc-h': settings.accent, ...style } as CSSProperties}
        onPointerDown={(event) => {
          const target = event.target as HTMLElement;
          if (!target.closest('[data-fly]') && !target.closest('[data-flybtn]')) setFly('');
          if (!target.closest('[data-menu]')) setMenu(null);
        }}
        onKeyDown={(event) => {
          if (locked) return;
          if (event.key === 'Escape') {
            setFly('');
            setMenu(null);
            setHover(null);
          }
          if (event.key === 'Enter' && event.target === deskRef.current) selected.forEach(open);
          if ((event.metaKey || event.ctrlKey) && event.code === 'Space') {
            event.preventDefault();
            toggleFly('start');
          }
        }}
      >
        <Wallpaper index={settings.wallpaper} dark={dark} />
        <div
          className="dos-desktop"
          ref={deskRef}
          tabIndex={0}
          aria-label="Desktop"
          onPointerDown={selectDesktop}
          onContextMenu={(event) => {
            if (event.target !== event.currentTarget) return;
            event.preventDefault();
            const rect = event.currentTarget.getBoundingClientRect();
            setMenu({
              x: clamp(event.clientX - rect.left, 4, rect.width - 218),
              y: clamp(event.clientY - rect.top, 4, rect.height - 216),
            });
          }}
        >
          <div
            className="dos-desktop-icons"
            style={{
              gridTemplateRows: `repeat(${Math.max(1, Math.floor((bounds.h - 16) / 98))},94px)`,
            }}
          >
            {apps
              .filter((app) => app.onDesktop !== false)
              .map((app, i) => (
                <button
                  type="button"
                  className={cn('dos-desktop-icon', selected.includes(app.id) && 'is-selected')}
                  key={app.id}
                  ref={(el) => {
                    if (el) iconRefs.current.set(app.id, el);
                    else iconRefs.current.delete(app.id);
                  }}
                  style={{ animationDelay: `${i * 30}ms` }}
                  onPointerDown={(event) => {
                    event.stopPropagation();
                    setFly('');
                    setMenu(null);
                    setSelected((ids) =>
                      event.shiftKey || event.ctrlKey || event.metaKey
                        ? ids.includes(app.id)
                          ? ids.filter((id) => id !== app.id)
                          : [...ids, app.id]
                        : [app.id],
                    );
                  }}
                  onClick={(event) => {
                    if (event.detail === 0) open(app.id);
                  }}
                  onPointerUp={(event) => {
                    if (event.pointerType === 'touch') open(app.id);
                  }}
                  onDoubleClick={() => open(app.id)}
                >
                  <AppIcon app={app} size={42} />
                  <span>{app.name}</span>
                </button>
              ))}
          </div>
          {band && (
            <div
              className="dos-selection"
              style={{ left: band.x, top: band.y, width: band.w, height: band.h }}
            />
          )}
          {snap && (
            <div
              className="dos-snap-preview"
              style={{
                left: snap === 'r' ? bounds.w / 2 + 6 : 6,
                width: snap === 'max' ? bounds.w - 12 : bounds.w / 2 - 12,
                height: bounds.h - 12,
              }}
            />
          )}
          {size.w > 0 &&
            state.windows.map((win) => {
              const app = apps.find((a) => a.id === win.id);
              return (
                app && (
                  <DesktopWindowView
                    key={win.id}
                    win={win}
                    app={app}
                    bounds={bounds}
                    focused={state.focus === win.id}
                    onFocus={() => {
                      if (state.focus !== win.id) dispatch({ type: 'focus', id: win.id });
                    }}
                    onMin={() => minimize(win.id)}
                    onMax={() => dispatch({ type: 'maximize', id: win.id })}
                    onClose={() => close(win.id)}
                    onCommit={(patch) => dispatch({ type: 'patch', id: win.id, patch })}
                    setSnap={setSnap}
                  />
                )
              );
            })}
          {menu && (
            <div
              data-menu
              className="dos-context-menu dos-flyout"
              style={{ left: menu.x, top: menu.y }}
              role="menu"
            >
              {[
                { label: 'Refresh', action: () => setSelected([]), key: 'F5' },
                {
                  label: 'Next wallpaper',
                  action: () => setSettings({ wallpaper: (settings.wallpaper + 1) % 4 }),
                },
                {
                  label: dark ? 'Switch to light' : 'Switch to dark',
                  action: () => setSettings({ mode: dark ? 'light' : 'dark' }),
                },
                { label: 'Open Terminal', action: () => open('terminal') },
                { label: 'Personalize', action: () => open('settings') },
              ].map((item) => (
                <button
                  type="button"
                  role="menuitem"
                  key={item.label}
                  onClick={() => {
                    setMenu(null);
                    item.action();
                  }}
                >
                  {item.label}
                  <small>{item.key}</small>
                </button>
              ))}
            </div>
          )}
          <div className="dos-toasts" aria-live="polite">
            {toasts.map((note) => (
              <div className="dos-toast" key={note.id}>
                <span className="dos-toast-bell">
                  <Bell size={17} />
                </span>
                <button
                  type="button"
                  className="dos-toast-content"
                  onClick={() => note.app && open(note.app)}
                >
                  <small>{apps.find((a) => a.id === note.app)?.name ?? 'System'}</small>
                  <strong>{note.title}</strong>
                  <p>{note.body}</p>
                </button>
                <button
                  type="button"
                  className="dos-toast-dismiss"
                  aria-label="Dismiss notification"
                  onClick={() => setToasts((ts) => ts.filter((t) => t.id !== note.id))}
                >
                  <X size={12} />
                </button>
              </div>
            ))}
          </div>
        </div>
        {fly === 'start' && (
          <StartMenu
            query={query}
            setQuery={setQuery}
            recent={recent}
            onDismiss={() => setFly('')}
            onLock={() => {
              setFly('');
              setLocked(true);
            }}
          />
        )}
        {fly === 'qs' && (
          <QuickSettings value={qs} onChange={(patch) => setQs((q) => ({ ...q, ...patch }))} />
        )}
        {fly === 'cal' && <CalendarFlyout now={now} notes={notes} clear={() => setNotes([])} />}
        {hover && hoveredApp && hoveredWin && (
          <div
            className="dos-hover-preview dos-flyout"
            style={{ left: hover.left }}
            onPointerEnter={() => clearTimeout(hoverTimer.current)}
            onPointerLeave={leaveTaskbar}
          >
            <header>
              <AppIcon app={hoveredApp} size={16} />
              <strong>{hoveredApp.name}</strong>
              <button
                type="button"
                aria-label={`Close ${hoveredApp.name}`}
                onClick={() => close(hoveredApp.id)}
              >
                <X size={12} />
              </button>
            </header>
            <button type="button" className="dos-preview-image" onClick={() => open(hoveredApp.id)}>
              <WindowPreview
                source={
                  rootRef.current?.querySelector(
                    `[data-app-id="${CSS.escape(hoveredApp.id)}"] .dos-window-body`,
                  ) ?? null
                }
                width={geometry(hoveredWin, bounds).w}
                height={geometry(hoveredWin, bounds).h - 40}
              />
            </button>
          </div>
        )}
        <footer className="dos-taskbar">
          <div className="dos-system-status">
            <i />
            <span>
              <strong>{product}</strong>
              <small>All systems normal</small>
            </span>
          </div>
          <nav
            className={cn('dos-taskbar-apps', settings.align === 'left' && 'is-left')}
            aria-label="Taskbar"
          >
            <button
              type="button"
              data-flybtn
              className={cn('dos-tb-button', fly === 'start' && 'is-active')}
              aria-label="Start"
              aria-expanded={fly === 'start'}
              title="Start"
              onClick={() => {
                setQuery('');
                toggleFly('start');
              }}
            >
              <StartGlyph />
            </button>
            <button
              type="button"
              data-flybtn
              className="dos-taskbar-search"
              aria-label="Search"
              onClick={() => {
                setQuery('');
                setFly('start');
              }}
            >
              <Search size={15} />
              <span>Search</span>
            </button>
            {taskbarApps.map((app) => {
              const win = state.windows.find((w) => w.id === app.id),
                active = !!win && !win.min && state.focus === app.id;
              return (
                <button
                  type="button"
                  className={cn('dos-tb-button', active && 'is-active')}
                  key={app.id}
                  ref={(el) => {
                    if (el) taskRefs.current.set(app.id, el);
                    else taskRefs.current.delete(app.id);
                  }}
                  aria-label={app.name}
                  title={app.name}
                  onClick={() => taskbarClick(app.id)}
                  onPointerEnter={() => enterTaskbar(app.id)}
                  onPointerLeave={leaveTaskbar}
                >
                  <AppIcon app={app} size={24} />
                  {win && <i className={active ? 'is-focused' : ''} />}
                </button>
              );
            })}
            {taskbarApps.length < pinned.length && (
              <button
                type="button"
                data-flybtn
                className="dos-tb-button"
                aria-label="More apps"
                title="More apps"
                onClick={() => setFly('start')}
              >
                <ChevronUp size={17} />
              </button>
            )}
          </nav>
          <div className="dos-system-tray">
            <button
              type="button"
              data-flybtn
              aria-label="Quick settings"
              aria-expanded={fly === 'qs'}
              className={fly === 'qs' ? 'is-active' : ''}
              onClick={() => toggleFly('qs')}
            >
              <span className="dos-tray-network">
                {qs.wifi && !qs.air ? <Wifi size={16} /> : <WifiOff size={16} />}
                <Volume2 size={17} />
              </span>
              <BatteryFull size={20} />
            </button>
            <button
              type="button"
              data-flybtn
              aria-label="Notifications and calendar"
              aria-expanded={fly === 'cal'}
              className={cn('dos-clock', fly === 'cal' && 'is-active')}
              onClick={() => toggleFly('cal')}
            >
              <span>{now.toLocaleTimeString([], { hour: 'numeric', minute: '2-digit' })}</span>
              <small>
                {now.toLocaleDateString([], { day: '2-digit', month: '2-digit', year: 'numeric' })}
              </small>
              {notes.length > 0 && <b>{notes.length}</b>}
            </button>
            {qs.focus && <Moon size={13} />}
          </div>
        </footer>
        <div className="dos-brightness" style={{ opacity: (1 - qs.bright / 100) * 0.7 }} />
        <div className="dos-night" style={{ opacity: qs.night ? 0.22 : 0 }} />
        {locked && (
          <button
            type="button"
            className={cn('dos-lock-screen', unlocking && 'is-unlocking')}
            aria-label="Unlock"
            autoFocus
            onClick={() => {
              if (unlocking) return;
              setUnlocking(true);
              later(() => {
                setLocked(false);
                setUnlocking(false);
              }, 420);
            }}
          >
            <Wallpaper index={settings.wallpaper} dark />
            <div className="dos-lock-content">
              <p>
                {now.toLocaleDateString([], { weekday: 'long', month: 'long', day: 'numeric' })}
              </p>
              <time>
                {now
                  .toLocaleTimeString([], { hour: 'numeric', minute: '2-digit' })
                  .replace(/\s?[AP]M/i, '')}
              </time>
              <div>
                <Avatar name={user.name} size={64} />
                <strong>{user.name}</strong>
                <span>Click anywhere to unlock</span>
                <small>Visual lock · not an authentication boundary</small>
              </div>
            </div>
          </button>
        )}
      </div>
    </DesktopProvider.Provider>
  );
}
export default DesktopOS;
