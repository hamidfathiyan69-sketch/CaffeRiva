import type { Bounds, DesktopApp, DesktopWindow, Rect, WindowState } from './types';

export const TASKBAR_HEIGHT = 48;
export const clamp = (v: number, min: number, max: number) =>
  Math.max(min, Math.min(v, Math.max(min, max)));
export const initialWindowState: WindowState = { windows: [], focus: '', top: 10 };
export type WindowAction =
  | { type: 'open'; app: DesktopApp; bounds: Bounds }
  | { type: 'focus' | 'close' | 'minimize' | 'maximize'; id: string }
  | { type: 'patch'; id: string; patch: Partial<Rect & Pick<DesktopWindow, 'max' | 'snap'>> };

export function geometry(win: DesktopWindow, bounds: Bounds): Rect {
  const { w, h } = bounds;
  if (win.max || w < 640) return { x: 0, y: 0, w, h };
  if (win.snap)
    return {
      x: win.snap === 'r' ? Math.floor(w / 2) : 0,
      y: 0,
      w: win.snap === 'r' ? Math.ceil(w / 2) : Math.floor(w / 2),
      h,
    };
  const width = Math.min(win.w, w),
    height = Math.min(win.h, h);
  return { x: clamp(win.x, 0, w - width), y: clamp(win.y, 0, h - 40), w: width, h: height };
}

function nextFocus(windows: DesktopWindow[]) {
  return windows.filter((w) => !w.min).sort((a, b) => b.z - a.z)[0]?.id ?? '';
}

export function windowReducer(state: WindowState, action: WindowAction): WindowState {
  const z = state.top + 1;
  if (action.type === 'open') {
    const { app, bounds } = action;
    if (state.windows.some((w) => w.id === app.id))
      return windowReducer(state, { type: 'focus', id: app.id });
    const w = clamp(app.width ?? 680, Math.min(340, bounds.w), bounds.w - 40);
    const h = clamp(app.height ?? 460, Math.min(240, bounds.h), bounds.h - 40);
    const n = state.windows.filter((w) => !w.min).length;
    const win: DesktopWindow = {
      id: app.id,
      w,
      h,
      x: Math.round(clamp((bounds.w - w) / 2 + (n - 1) * 28, 8, bounds.w - w - 8)),
      y: Math.round(clamp((bounds.h - h) / 2 + (n - 1) * 24 - 10, 8, bounds.h - h - 8)),
      z,
      min: false,
      max: false,
      snap: '',
    };
    return { windows: [...state.windows, win], focus: app.id, top: z };
  }
  if (!state.windows.some((w) => w.id === action.id)) return state;
  if (action.type === 'close') {
    const windows = state.windows.filter((w) => w.id !== action.id);
    return {
      ...state,
      windows,
      focus: state.focus === action.id ? nextFocus(windows) : state.focus,
    };
  }
  if (action.type === 'minimize') {
    const windows = state.windows.map((w) => (w.id === action.id ? { ...w, min: true } : w));
    return {
      ...state,
      windows,
      focus: state.focus === action.id ? nextFocus(windows) : state.focus,
    };
  }
  if (action.type === 'focus')
    return {
      windows: state.windows.map((w) => (w.id === action.id ? { ...w, z, min: false } : w)),
      focus: action.id,
      top: z,
    };
  return {
    ...state,
    windows: state.windows.map((w) =>
      w.id !== action.id
        ? w
        : action.type === 'patch'
          ? { ...w, ...action.patch }
          : { ...w, max: !(w.max || w.snap), snap: '' },
    ),
  };
}
