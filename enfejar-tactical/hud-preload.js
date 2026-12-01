// hud-preload.js — bridge between the floating HUD window and the main process
const { contextBridge, ipcRenderer } = require('electron');
contextBridge.exposeInMainWorld('api', {
  navigate: (u) => ipcRenderer.send('navigate', u),
  send: (ch, d) => ipcRenderer.send(ch, d),
  onUpdate: (cb) => ipcRenderer.on('tactical:update', (e, p) => cb(p)),
  drag: (dx, dy) => ipcRenderer.send('hud:drag', { dx, dy }),
  close: () => ipcRenderer.send('hud:close'),
  reset: () => ipcRenderer.send('hud:reset'),
});
