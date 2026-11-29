# Desktop OS · Caffè Riva

A reusable React desktop shell with draggable/resizable windows, taskbar, searchable Start menu, live window previews, notifications, quick settings, wallpapers, and seven interactive demo apps. The original restaurant carousel is preserved at **`/menu`**; the desktop demo is at **`/`**.

> This is a front-end demonstration, not an operating system or a production SaaS backend. Agent answers, analytics, revenue, tickets, deployment logs, connectivity, battery and device controls are simulated. No shell commands, database queries, emails or deployments are executed. The visual lock is **not authentication**.

## Run

Requires **Node.js 22.12+** (validated with 22.22.3).

```bash
npm ci
npm run dev                 # http://localhost:5173; binds to 0.0.0.0
npm run build               # strict TypeScript + production bundle
npm run preview
```

Production hosting needs an SPA fallback to `index.html` for `/menu` direct navigation. Never expose the Vite development server as a production server.

## Checks

```bash
npm test                    # 18 unit tests: window reducer, geometry, local replies
npm run typecheck
npm run format:check
npm audit

npx playwright install --with-deps chromium
npm run test:e2e             # desktop + mobile Chromium
```

The browser suite covers boot, overflow, agent streaming/isolation, search, terminal input safety, themes, calendar, visual lock, minimize/restore, drag/resize/maximize, live previews, helpdesk and simulated deployment notifications. Desktop-only drag tests deliberately skip the mobile project. `PLAYWRIGHT_CHROMIUM_EXECUTABLE_PATH` optionally points at an existing Chromium installation; normally leave it unset.

## Structure

```text
index.html → src/main.tsx → src/App.tsx
  /       → src/components/demo.tsx
              └─ ui/desktop-os.tsx       public component + shell composition
  /menu   → components/restaurant-page.tsx (lazy loaded)
              └─ ui/dish-orbit-carousel.tsx (existing GSAP experience)

src/components/desktop/
  types.ts                    public contracts and internal window types
  config.ts                   built-in app catalog, accents, wallpaper names
  engine.ts                   pure reducer, geometry, bounds, stacking, focus
  context.ts                  useDesktop context; no external store required
  hooks.ts                    lifecycle-safe timers and clock
  window.tsx                  drag, resize, snap, titlebar, keyboard controls
  panels.tsx                  Start, quick settings, calendar/notifications
  visuals.tsx                 Lucide icons, avatar and original SVG wallpapers
  preview.tsx                 inert DOM mirrors; no second React app instance
  desktop.css                 scoped .dos-* layout, tokens, responsiveness
  apps/                       independently maintained demo dashboards
  __tests__/engine.test.ts
src/index.css                 Tailwind v4 import, host styles, restaurant styles
src/lib/utils.ts              cn (clsx + tailwind-merge)
tests/desktop.spec.ts          browser acceptance tests
components.json               shadcn/ui generator aliases
```

`@/*` resolves to **`src/*`**, so the requested `/components/ui/desktop-os.tsx` lives at **`src/components/ui/desktop-os.tsx`**, not in an additional root-level `components/` folder. This is already the default `ui` path in `components.json`. Keeping this single canonical location prevents conflicting imports and lets the shadcn CLI discover the component correctly.

The project **already supports shadcn structure, Tailwind v4 and strict TypeScript**. Do not reinitialize it. For a fresh project only:

```bash
npm create vite@latest my-desktop -- --template react-ts
cd my-desktop
npm install
npm install -D tailwindcss@4.3.5 @tailwindcss/vite@4.3.5
npm install lucide-react@0.468.0 clsx@2.1.1 tailwind-merge@2.6.2
# Configure @/* → ./src/* in TypeScript and Vite; add the Tailwind Vite plugin.
# Add @import "tailwindcss"; to src/index.css.
npx shadcn@latest init
```

In the CLI, keep the component alias at `@/components/ui`, styles at `src/index.css`, and `rsc: false` for Vite. No Radix provider, charting library, animation library, images or additional context package is required by Desktop OS. GSAP remains exclusively for the preserved restaurant route.

## Use the component

```tsx
import { DesktopOS } from '@/components/ui/desktop-os';

export default function Demo() {
  return (
    <div className="flex min-h-screen w-full items-center justify-center p-2 sm:p-6">
      <DesktopOS
        className="h-[760px] max-w-[1280px] shadow-2xl"
        user={{ name: 'Mouse Zayd', email: 'mouse@acme.dev' }}
        defaultOpen={['analytics', 'agents']}
        mode="dark"
      />
    </div>
  );
}
```

| Prop | Default | Contract |
| --- | --- | --- |
| `apps` | `DESKTOP_APPS` | App definitions; use unique, stable `id` values |
| `user` | Mouse / mouse@acme.dev | Display identity only, not an authenticated session |
| `defaultOpen` | `['analytics']` | Opened once after the shell has measured its container |
| `wallpaper` | `0` | Bloom, Aurora, Dune, Graphite: indices 0–3 |
| `accent` | `214` | Hue, 0–360 |
| `mode` | `'system'` | `'light'`, `'dark'`, or device/page dark theme |
| `align` | `'center'` | `'center'` or `'left'` taskbar alignment |
| `product` | `'Acme Cloud'` | Status widget and About name |
| `className`, `style` | — | Container appearance; default height 720px |

`DesktopApp` supports `id`, `name`, `glyph`, `icon`, `hue`, `content`, `width`, `height`, `pinned`, `onDesktop` and `description`. Built-in IDs render their dashboard if `content` is omitted. Public types, `DESKTOP_APPS`, `AppIcon`, `useDesktop`, and the default/named `DesktopOS` exports are available from the UI entry point.

```tsx
import { DesktopOS, DESKTOP_APPS, useDesktop } from '@/components/ui/desktop-os';

function Workspace() {
  const { notify, open } = useDesktop();
  return (
    <button onClick={() => {
      notify({ title: 'Report ready', app: 'reports' });
      open('analytics');
    }}>
      View report
    </button>
  );
}

const apps = [
  ...DESKTOP_APPS,
  { id: 'reports', name: 'Reports', glyph: 'folder' as const, content: <Workspace /> },
];

export function CustomDesktop() {
  return <DesktopOS apps={apps} defaultOpen={['reports']} product="My Workspace" />;
}
```

`useDesktop` must be called inside window content below `<DesktopOS>`. It provides `open`, `close`, `notify`, `settings`, typed `setSettings`, `user`, `apps`, `dark`, and `product`. All state is **in memory**; reloading resets it. Closing an app unmounts it and cancels its pending demo timers; minimizing keeps its state alive. No credentials or workspace data are persisted.

## Interaction and accessibility

- Mouse: double-click desktop icons; drag title bars; resize on all edges/corners; drag to left/right/top edges to snap or maximize.
- Touch: tap desktop icons; windows use the entire workspace below 640px; overflow apps remain in Start.
- Keyboard: Tab and Enter/Space activate controls; Escape dismisses menus; Ctrl/Cmd + Space opens Start; Alt + F10 maximizes/restores; Alt + F4 closes the focused window where the browser permits; Alt + Shift + arrow keys moves it.
- App layouts respond to their **window container width**, not just the browser viewport. Agent selection and Settings navigation stay available on mobile.
- Focus indicators, accessible labels, live message/log regions, reduced-motion support, and inert lock-screen background are included.
- Hover previews mirror the existing app DOM, with namespaced SVG IDs and no duplicate React effects. Embedded active content is excluded. Custom canvas/WebGL pixels and closed shadow roots cannot be mirrored; provide a static alternative for such apps.

## Assets, versions and security boundaries

The desktop uses local CSS/SVG wallpapers and Lucide icons; it makes **no API, image or font requests**. The original `/menu` still uses its existing Unsplash image URLs; offline users will need locally hosted restaurant photography. External Google Fonts links were removed from the shared HTML, so fonts fall back to the system without third-party font requests.

Direct dependencies are exact-pinned in `package.json` and transitively locked in `package-lock.json`:

- React / React DOM **18.3.1**, Lucide **0.468.0**, clsx **2.1.1**, tailwind-merge **2.6.2**.
- Existing restaurant animation: GSAP **3.15.1**.
- Vite **6.4.6**, TypeScript **5.7.3**, Tailwind / Tailwind Vite plugin **4.3.5**, React Vite plugin **4.7.0**.
- Vitest **4.1.12**, Playwright Test **1.58.2**, Prettier **3.8.1**. Type package versions are pinned in the manifest.

No backend, HTTP/WebSocket client, database, auth system or secret store exists in the runnable web app. Real integrations should introduce a service/transport layer and server-side authentication/authorization, input validation, rate limiting, and secret management. Never put an AI/API key in `VITE_*` variables or client props. The host allowlist permits localhost and Arena's `.e2b.app` previews, not arbitrary hostnames.

See **[docs/Desktop-Audit.fa.md](docs/Desktop-Audit.fa.md)** for the Persian baseline audit, technical change reasons, limitations and open integration questions. Existing Android archives, Android setup script and SaynaIDE documents were not rewritten or executed as part of this web integration.

## Real Linux / Windows VM projects (optional, separate downloads)

The React desktop above remains a front-end demo. For an actual Linux or Windows guest with a browser viewer and persistent virtual disk, see **[virtual-machines/README.md](virtual-machines/README.md)**. Independent source-kit ZIPs are in **[virtual-machines/packages](virtual-machines/packages)**, each with Persian instructions and `START.cmd`/`CHECK.cmd` launchers. These require a suitable Windows 11 x86-64 host with Docker Desktop and working nested KVM; Windows needs its own valid license. They are not preinstalled operating-system images and were not VM-boot-tested in this sandbox. No `npm` command is needed to run those separate kits.
