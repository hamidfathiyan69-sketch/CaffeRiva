import { describe, expect, it } from 'vitest';
import { clamp, geometry, initialWindowState, windowReducer } from '../engine';
import { demoReply } from '../apps/agents';
import { DESKTOP_APPS } from '../config';
import type { DesktopWindow } from '../types';
const bounds = { w: 1200, h: 720 };
const open = (state = initialWindowState, index = 0) =>
  windowReducer(state, { type: 'open', app: DESKTOP_APPS[index], bounds });
describe('window engine', () => {
  it('opens centered windows with deterministic stacking', () => {
    const first = open();
    const second = open(first, 1);
    expect(first.windows[0]).toMatchObject({ x: 192, y: 76, w: 760, h: 500, z: 11 });
    expect(second.focus).toBe('agents');
    expect(second.windows[1].z).toBe(12);
  });
  it('does not duplicate an already running app', () => {
    const state = open(open());
    expect(state.windows).toHaveLength(1);
    expect(state.top).toBe(12);
  });
  it('restores a minimized app and transfers focus', () => {
    let state = open(open(), 1);
    state = windowReducer(state, { type: 'minimize', id: 'agents' });
    expect(state.focus).toBe('analytics');
    expect(state.windows[1].min).toBe(true);
    state = open(state, 1);
    expect(state.windows[1].min).toBe(false);
    expect(state.focus).toBe('agents');
  });
  it('focuses the next highest visible window on close', () => {
    const state = windowReducer(open(open(), 1), { type: 'close', id: 'agents' });
    expect(state.focus).toBe('analytics');
    expect(state.windows).toHaveLength(1);
  });
  it('ignores events for unknown windows', () => {
    const state = open();
    expect(windowReducer(state, { type: 'close', id: 'missing' })).toBe(state);
  });
  it('preserves restore geometry when maximizing', () => {
    const first = open();
    const max = windowReducer(first, { type: 'maximize', id: 'analytics' });
    expect(geometry(max.windows[0], bounds)).toEqual({ x: 0, y: 0, ...bounds });
    expect(windowReducer(max, { type: 'maximize', id: 'analytics' }).windows[0]).toEqual(
      first.windows[0],
    );
  });
  it('restores snapped windows with maximize control', () => {
    const state = windowReducer(open(), { type: 'patch', id: 'analytics', patch: { snap: 'l' } });
    const restored = windowReducer(state, { type: 'maximize', id: 'analytics' });
    expect(restored.windows[0]).toMatchObject({ snap: '', max: false });
  });
  it('tiles odd-width workspaces without a gap', () => {
    const win = open().windows[0];
    const left = geometry({ ...win, snap: 'l' }, { w: 1001, h: 720 });
    const right = geometry({ ...win, snap: 'r' }, { w: 1001, h: 720 });
    expect(left.w + right.w).toBe(1001);
    expect(right.x).toBe(left.w);
  });
  it('keeps the titlebar accessible after viewport shrink', () => {
    const win: DesktopWindow = { ...open().windows[0], x: 1000, y: 1000 };
    const rect = geometry(win, { w: 700, h: 500 });
    expect(rect.x).toBe(0);
    expect(rect.y).toBeLessThanOrEqual(460);
    expect(rect.w).toBe(700);
  });
  it('uses the full workspace on mobile without destroying desktop dimensions', () => {
    const win = open().windows[0];
    expect(geometry(win, { w: 390, h: 796 })).toEqual({ x: 0, y: 0, w: 390, h: 796 });
    expect(win.w).toBe(760);
  });
  it('never creates a negative size on tiny surfaces', () => {
    const state = windowReducer(initialWindowState, {
      type: 'open',
      app: DESKTOP_APPS[0],
      bounds: { w: 100, h: 100 },
    });
    expect(state.windows[0].w).toBe(100);
    expect(state.windows[0].h).toBe(100);
  });
  it('clamps values even for inverted bounds', () => {
    expect(clamp(-1, 0, 10)).toBe(0);
    expect(clamp(20, 0, 10)).toBe(10);
    expect(clamp(5, 10, 1)).toBe(10);
  });
});
describe('local agent fixtures', () => {
  it.each([
    ['MRR', '$84,230'],
    ['churn', '2.4%'],
    ['deploy', 'v2.4.1'],
    ['sql', 'SELECT'],
    ['hello', '12.4%'],
  ])('answers %s deterministically', (question, expected) => {
    expect(demoReply(question)).toContain(expected);
  });
  it('uses the selected agent rather than mixing conversations', () => {
    expect(demoReply('hello', 'sql')).toContain('SELECT');
    expect(demoReply('hello', 'support')).toContain('draft');
  });
});
