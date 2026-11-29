import { createContext, useContext } from 'react';
import type { DesktopContext } from './types';
export const DesktopProvider = createContext<DesktopContext | null>(null);
export function useDesktop() {
  const context = useContext(DesktopProvider);
  if (!context) throw new Error('useDesktop must be used inside <DesktopOS>');
  return context;
}
