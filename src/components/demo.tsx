import { DesktopOS } from '@/components/ui/desktop-os';
const DEFAULT_APPS = ['analytics', 'agents'];
export default function Demo() {
  return (
    <main className="desktop-page">
      <DesktopOS
        className="desktop-demo"
        mode="dark"
        user={{ name: 'Mouse Zayd', email: 'mouse@acme.dev' }}
        defaultOpen={DEFAULT_APPS}
      />
    </main>
  );
}
