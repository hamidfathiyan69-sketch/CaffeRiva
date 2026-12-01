/*
 * main.js — Enfejar Tactical (Electron)
 * Two windows:
 *   - hudWin : small, transparent, always-on-top, draggable floating monitor
 *              with a manual URL box + the tactical number.
 *   - siteWin: a plain browser window that loads the crash site; an injected
 *              preload scrapes multipliers and feeds them to the engine.
 */
const { app, BrowserWindow, ipcMain } = require('electron');
const path = require('path');
const T = require('./tactical');

let hudWin = null;
let siteWin = null;
let simTimer = null;

const state = {
  history: Array.from({ length: 40 }, () => T.sampleCrash()),
  strategy: 'balanced',
  margin: 25,
  sim: false,
};

const clampN = (v, a, b) => Math.max(a, Math.min(b, v));

function compute() {
  const pred = T.predictNext(state.history, state.strategy);
  const tac = T.tacticalCashout(pred.value, pred.confidence, state.margin);
  const fc = T.forecast(state.history, state.margin, state.strategy, 3);
  return {
    predicted: pred.value,
    confidence: pred.confidence,
    cashout: tac.cashout,
    margin: tac.marginPct,
    history: state.history.slice(-24),
    samples: state.history.length,
    forecast: fc,
    strategy: state.strategy,
    sim: state.sim,
  };
}

function pushHistory(v) {
  v = parseFloat(v);
  if (!Number.isFinite(v) || v <= 0) return;
  v = clampN(Number(v.toFixed(2)), 1, 1000);
  state.history = [...state.history.slice(-119), v];
  emit();
}

function emit() {
  if (hudWin && hudWin.webContents) hudWin.webContents.send('tactical:update', compute());
}

function setSim(on) {
  state.sim = on;
  if (simTimer) { clearInterval(simTimer); simTimer = null; }
  if (on) simTimer = setInterval(() => pushHistory(T.sampleCrash()), 2200);
  emit();
}

function createHud() {
  hudWin = new BrowserWindow({
    width: 250,
    height: 210,
    transparent: true,
    frame: false,
    alwaysOnTop: true,
    resizable: true,
    webPreferences: {
      preload: path.join(__dirname, 'hud-preload.js'),
      contextIsolation: true,
      nodeIntegration: false,
    },
  });
  hudWin.loadFile('hud.html');
  hudWin.setAlwaysOnTop(true, 'screen-saver');
}

function ensureSite() {
  if (siteWin) return siteWin;
  siteWin = new BrowserWindow({
    width: 1100,
    height: 720,
    show: true,
    webPreferences: {
      preload: path.join(__dirname, 'injected.js'),
      contextIsolation: true,
      nodeIntegration: false,
    },
  });
  return siteWin;
}

ipcMain.on('navigate', (e, url) => {
  const w = ensureSite();
  if (!/^https?:\/\//i.test(url)) url = 'https://' + url;
  w.loadURL(url);
});
ipcMain.on('site:round', (e, v) => pushHistory(v));
ipcMain.on('ui:add', (e, v) => pushHistory(v));
ipcMain.on('ui:sim', (e, on) => setSim(on));
ipcMain.on('ui:strategy', (e, s) => { state.strategy = s; emit(); });
ipcMain.on('ui:margin', (e, m) => { state.margin = clampN(Number(m) || 25, 5, 60); emit(); });
ipcMain.on('hud:drag', (e, d) => {
  if (!hudWin) return;
  const [x, y] = hudWin.getPosition();
  hudWin.setPosition(x + d.dx, y + d.dy);
});
ipcMain.on('hud:close', () => hudWin && hudWin.hide());
ipcMain.on('hud:reset', () => {
  state.history = Array.from({ length: 40 }, () => T.sampleCrash());
  emit();
});

app.whenReady().then(() => { createHud(); emit(); });
app.on('window-all-closed', () => { if (process.platform !== 'darwin') app.quit(); });
