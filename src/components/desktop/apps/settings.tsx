import { useState } from 'react';
import { useDesktop } from '../context';
import { ACCENTS, WALLPAPERS } from '../config';
import type { DesktopSettings } from '../types';
import { Wallpaper, StartGlyph } from '../visuals';
import { Card, Segmented } from './shared';
export function SettingsApp() {
  const { settings, setSettings, dark, product } = useDesktop();
  const [pane, setPane] = useState('Personalization');
  return (
    <div className="dos-settings">
      <aside>
        {['Personalization', 'Taskbar', 'About'].map((p) => (
          <button
            type="button"
            className={pane === p ? 'is-active' : ''}
            key={p}
            onClick={() => setPane(p)}
          >
            {p}
          </button>
        ))}
      </aside>
      <section>
        <h1>{pane}</h1>
        {pane === 'Personalization' && (
          <>
            <Card>
              <h3>Background</h3>
              <div className="dos-wallpaper-options">
                {WALLPAPERS.map((name, i) => (
                  <button
                    type="button"
                    aria-label={name}
                    aria-pressed={settings.wallpaper === i}
                    key={name}
                    onClick={() => setSettings({ wallpaper: i })}
                  >
                    <span>
                      <Wallpaper index={i} dark={dark} mini />
                    </span>
                    <small>{name}</small>
                  </button>
                ))}
              </div>
            </Card>
            <Card className="dos-setting-row">
              <div>
                <h3>Mode</h3>
                <small>System follows your device</small>
              </div>
              <Segmented
                value={settings.mode}
                options={['system', 'light', 'dark']}
                onChange={(value) => setSettings({ mode: value as DesktopSettings['mode'] })}
              />
            </Card>
            <Card>
              <h3>Accent color</h3>
              <div className="dos-accents">
                {ACCENTS.map((hue) => (
                  <button
                    type="button"
                    key={hue}
                    aria-label={`Accent ${hue}`}
                    aria-pressed={settings.accent === hue}
                    onClick={() => setSettings({ accent: hue })}
                    style={{ background: `hsl(${hue} 90% 55%)` }}
                  />
                ))}
              </div>
            </Card>
          </>
        )}
        {pane === 'Taskbar' && (
          <Card className="dos-setting-row">
            <div>
              <h3>Taskbar alignment</h3>
              <small>Where the app icons sit</small>
            </div>
            <Segmented
              value={settings.align}
              options={['center', 'left']}
              onChange={(value) => setSettings({ align: value as DesktopSettings['align'] })}
            />
          </Card>
        )}
        {pane === 'About' && (
          <Card className="dos-about">
            <StartGlyph />
            <div>
              <h3>{product}</h3>
              <p>A desktop shell for SaaS dashboards.</p>
              <small>Desktop OS · Version 1.0 · Interactive demo</small>
            </div>
          </Card>
        )}
      </section>
    </div>
  );
}
