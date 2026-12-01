// hud.js — floating monitor UI logic
const $ = (id) => document.getElementById(id);
const api = window.api;

function navigate() {
  const u = $('url').value.trim();
  if (u) api.navigate(u);
}
$('go').onclick = navigate;
$('url').addEventListener('keydown', (e) => { if (e.key === 'Enter') navigate(); });

$('margin').oninput = () => {
  $('marginv').textContent = $('margin').value;
  api.send('ui:margin', Number($('margin').value));
};
$('strategy').onchange = () => api.send('ui:strategy', $('strategy').value);

let simOn = false;
$('sim').onclick = () => {
  simOn = !simOn;
  $('sim').classList.toggle('on', simOn);
  api.send('ui:sim', simOn);
};

function add() {
  const v = parseFloat($('add').value.replace(',', '.'));
  if (Number.isFinite(v)) { api.send('ui:add', v); $('add').value = ''; }
}
$('addb').onclick = add;
$('add').addEventListener('keydown', (e) => { if (e.key === 'Enter') add(); });

$('x').onclick = () => api.close();
$('reset').onclick = () => api.reset();

// drag the frameless window by its body (ignore interactive controls)
let drag = false, lx = 0, ly = 0;
$('hud').addEventListener('mousedown', (e) => {
  if (e.target.closest('input,button,select')) return;
  drag = true; lx = e.clientX; ly = e.clientY;
});
window.addEventListener('mouseup', () => { drag = false; });
window.addEventListener('mousemove', (e) => {
  if (!drag) return;
  const dx = e.clientX - lx, dy = e.clientY - ly;
  lx = e.clientX; ly = e.clientY;
  api.drag(dx, dy);
});

api.onUpdate((p) => {
  $('num').textContent = p.cashout.toFixed(2) + '×';
  $('pred').textContent = p.predicted.toFixed(2) + '×';
  $('margin').textContent = p.margin.toFixed(0) + '%';
  $('conf').textContent = (p.confidence * 100).toFixed(0) + '%';
  $('strat').textContent = p.strategy + (p.sim ? ' · sim' : '');
});
