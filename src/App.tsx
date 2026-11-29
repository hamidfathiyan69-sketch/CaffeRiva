import Demo from '@/components/demo';
import { lazy, Suspense } from 'react';
const RestaurantPage = lazy(() => import('@/components/restaurant-page'));

// Preserve the existing experience without introducing a router dependency.
export default function App() {
  return window.location.pathname.replace(/\/$/, '') === '/menu' ? (
    <Suspense fallback={<main aria-busy="true" className="min-h-screen" />}>
      <RestaurantPage />
    </Suspense>
  ) : (
    <Demo />
  );
}
