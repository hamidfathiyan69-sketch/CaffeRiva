import type { CSSProperties, ReactNode } from 'react';

export type DesktopGlyph =
  | 'chart'
  | 'spark'
  | 'coin'
  | 'inbox'
  | 'rocket'
  | 'terminal'
  | 'gear'
  | 'folder'
  | 'chat'
  | 'db';
export type DesktopApp = {
  id: string;
  name: string;
  glyph?: DesktopGlyph;
  icon?: ReactNode;
  hue?: number;
  content?: ReactNode;
  width?: number;
  height?: number;
  pinned?: boolean;
  onDesktop?: boolean;
  description?: string;
};
export type DesktopUser = { name: string; email?: string };
export type DesktopSettings = {
  wallpaper: number;
  mode: 'system' | 'light' | 'dark';
  accent: number;
  align: 'center' | 'left';
};
export type DesktopNotice = { id: number; title: string; body?: string; app?: string; t: number };
export type DesktopContext = {
  open: (id: string) => void;
  close: (id: string) => void;
  notify: (notice: { title: string; body?: string; app?: string }) => void;
  settings: DesktopSettings;
  setSettings: (patch: Partial<DesktopSettings>) => void;
  user: DesktopUser;
  apps: DesktopApp[];
  dark: boolean;
  product: string;
};
export type DesktopOSProps = {
  apps?: DesktopApp[];
  user?: DesktopUser;
  defaultOpen?: string[];
  wallpaper?: number;
  accent?: number;
  mode?: DesktopSettings['mode'];
  align?: DesktopSettings['align'];
  product?: string;
  className?: string;
  style?: CSSProperties;
};
export type Bounds = { w: number; h: number };
export type Rect = { x: number; y: number; w: number; h: number };
export type Snap = '' | 'l' | 'r' | 'max';
export type DesktopWindow = Rect & {
  id: string;
  z: number;
  min: boolean;
  max: boolean;
  snap: '' | 'l' | 'r';
};
export type WindowState = { windows: DesktopWindow[]; focus: string; top: number };
