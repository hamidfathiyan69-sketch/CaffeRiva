import { useEffect, useRef } from 'react';
import {
  BatteryFull,
  Bell,
  Bluetooth,
  Moon,
  Plane,
  Power,
  Search,
  Sun,
  Volume2,
  VolumeX,
  Wifi,
  WifiOff,
} from 'lucide-react';
import { useDesktop } from './context';
import { AppIcon, Avatar } from './visuals';
import type { DesktopApp, DesktopNotice } from './types';
export type QuickState = {
  wifi: boolean;
  bt: boolean;
  focus: boolean;
  night: boolean;
  air: boolean;
  bright: number;
  vol: number;
};
export type Flyout = '' | 'start' | 'qs' | 'cal';
export function StartMenu({
  query,
  setQuery,
  recent,
  onLock,
  onDismiss,
}: {
  query: string;
  setQuery: (query: string) => void;
  recent: string[];
  onLock: () => void;
  onDismiss: () => void;
}) {
  const { apps, user, open, settings } = useDesktop();
  const ref = useRef<HTMLInputElement>(null);
  useEffect(() => {
    ref.current?.focus();
  }, []);
  const results = apps.filter((a) =>
    `${a.name} ${a.description ?? ''}`.toLowerCase().includes(query.toLowerCase().trim()),
  );
  const recommended = recent.length
    ? recent.map((id) => apps.find((a) => a.id === id)).filter((a): a is DesktopApp => !!a)
    : apps.slice(0, 4);
  return (
    <section
      data-fly
      className={`dos-flyout dos-start-menu ${settings.align === 'left' ? 'is-left' : ''}`}
      aria-label="Start menu"
      onKeyDown={(e) => {
        if (e.key === 'Escape') onDismiss();
      }}
    >
      <div className="dos-start-search">
        <Search size={15} />
        <input
          ref={ref}
          aria-label="Search apps"
          placeholder="Search for apps, dashboards and agents"
          value={query}
          onChange={(e) => setQuery(e.target.value)}
          onKeyDown={(e) => {
            if (e.key === 'Enter' && results[0]) open(results[0].id);
          }}
        />
      </div>
      <div className="dos-start-content">
        {query.trim() ? (
          <>
            <h2>{results.length ? 'Best match' : 'No results'}</h2>
            <div className="dos-search-results">
              {results.map((app) => (
                <button type="button" key={app.id} onClick={() => open(app.id)}>
                  <AppIcon app={app} size={32} />
                  <span>
                    <strong>{app.name}</strong>
                    <small>App · {app.description}</small>
                  </span>
                </button>
              ))}
            </div>
          </>
        ) : (
          <>
            <h2>Pinned</h2>
            <div className="dos-pinned-grid">
              {apps.map((app) => (
                <button type="button" key={app.id} onClick={() => open(app.id)}>
                  <AppIcon app={app} size={32} />
                  <span>{app.name}</span>
                </button>
              ))}
            </div>
            <h2 className="dos-recommended-title">Recommended</h2>
            <div className="dos-recommended">
              {recommended.slice(0, 6).map((app) => (
                <button type="button" key={app.id} onClick={() => open(app.id)}>
                  <AppIcon app={app} size={28} />
                  <span>
                    <strong>{app.name}</strong>
                    <small>{recent.length ? 'Recently opened' : app.description}</small>
                  </span>
                </button>
              ))}
            </div>
          </>
        )}
      </div>
      <footer>
        <div>
          <Avatar name={user.name} />
          <span>
            <strong>{user.name}</strong>
            <small>{user.email}</small>
          </span>
        </div>
        <button
          type="button"
          aria-label="Lock"
          title="Lock screen (visual demo only)"
          onClick={onLock}
        >
          <Power size={17} />
        </button>
      </footer>
    </section>
  );
}
export function QuickSettings({
  value,
  onChange,
}: {
  value: QuickState;
  onChange: (patch: Partial<QuickState>) => void;
}) {
  const { dark, setSettings } = useDesktop();
  const tiles = [
    {
      key: 'wifi',
      label: 'Wi-Fi',
      on: value.wifi && !value.air,
      icon: value.wifi && !value.air ? Wifi : WifiOff,
    },
    { key: 'bt', label: 'Bluetooth', on: value.bt, icon: Bluetooth },
    { key: 'air', label: 'Airplane', on: value.air, icon: Plane },
    { key: 'focus', label: 'Focus', on: value.focus, icon: Moon },
    { key: 'night', label: 'Night light', on: value.night, icon: Sun },
    { key: 'dark', label: 'Dark mode', on: dark, icon: Moon },
  ] as const;
  return (
    <section data-fly className="dos-flyout dos-quick-settings" aria-label="Quick settings panel">
      <div className="dos-quick-grid">
        {tiles.map((tile) => (
          <div key={tile.key}>
            <button
              type="button"
              aria-label={tile.label}
              aria-pressed={tile.on}
              onClick={() =>
                tile.key === 'dark'
                  ? setSettings({ mode: dark ? 'light' : 'dark' })
                  : onChange({ [tile.key]: !value[tile.key] })
              }
            >
              <tile.icon size={18} />
            </button>
            <span>{tile.label}</span>
          </div>
        ))}
      </div>
      <div className="dos-sliders">
        <label>
          <Sun size={17} />
          <input
            type="range"
            aria-label="Brightness"
            min={30}
            max={100}
            value={value.bright}
            onChange={(e) => onChange({ bright: Number(e.target.value) })}
          />
          <span>{value.bright}</span>
        </label>
        <label>
          {value.vol ? <Volume2 size={17} /> : <VolumeX size={17} />}
          <input
            type="range"
            aria-label="Volume"
            min={0}
            max={100}
            value={value.vol}
            onChange={(e) => onChange({ vol: Number(e.target.value) })}
          />
          <span>{value.vol}</span>
        </label>
      </div>
      <footer>
        <span>
          <BatteryFull size={19} />
          84%
        </span>
        <small>Demo device controls</small>
      </footer>
    </section>
  );
}
export function CalendarFlyout({
  now,
  notes,
  clear,
}: {
  now: Date;
  notes: DesktopNotice[];
  clear: () => void;
}) {
  const { apps, open } = useDesktop();
  const first = new Date(now.getFullYear(), now.getMonth(), 1).getDay();
  const days = new Date(now.getFullYear(), now.getMonth() + 1, 0).getDate();
  return (
    <section data-fly className="dos-calendar-panel" aria-label="Notifications and calendar panel">
      <div className="dos-flyout dos-notifications">
        <header>
          <h2>Notifications</h2>
          {!!notes.length && (
            <button type="button" onClick={clear}>
              Clear all
            </button>
          )}
        </header>
        <div>
          {notes.length ? (
            notes.map((note) => {
              const app = apps.find((a) => a.id === note.app);
              return (
                <button
                  type="button"
                  className="dos-notification"
                  key={note.id}
                  onClick={() => app && open(app.id)}
                >
                  {app ? <AppIcon app={app} size={28} /> : <Bell size={18} />}
                  <span>
                    <strong>{note.title}</strong>
                    <small>{note.body}</small>
                    <time>
                      {new Date(note.t).toLocaleTimeString([], {
                        hour: '2-digit',
                        minute: '2-digit',
                      })}
                    </time>
                  </span>
                </button>
              );
            })
          ) : (
            <p>No new notifications</p>
          )}
        </div>
      </div>
      <div className="dos-flyout dos-calendar">
        <h2>{now.toLocaleDateString([], { weekday: 'long', month: 'long', day: 'numeric' })}</h2>
        <div className="dos-calendar-grid">
          {['Su', 'Mo', 'Tu', 'We', 'Th', 'Fr', 'Sa'].map((day) => (
            <small key={day}>{day}</small>
          ))}
          {Array.from({ length: first }, (_, i) => (
            <span key={`blank${i}`} />
          ))}
          {Array.from({ length: days }, (_, i) => (
            <span key={i} className={i + 1 === now.getDate() ? 'is-today' : ''}>
              {i + 1}
            </span>
          ))}
        </div>
      </div>
    </section>
  );
}
