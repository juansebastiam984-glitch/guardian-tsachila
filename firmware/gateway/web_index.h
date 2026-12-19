// GENERADO por tools/embed_web.py desde web/index.html. No editar a mano.
#pragma once
static const char WEB_INDEX[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="es">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Guardián Tsáchila</title>
<style>
/* Todo local: sin CDN ni fuentes externas (debe funcionar sin internet). */
:root { --fondo:#14532d; --acento:#4ade80; }
body.verde    { --fondo:#14532d; --acento:#4ade80; }
body.amarillo { --fondo:#713f12; --acento:#facc15; }
body.rojo     { --fondo:#7f1d1d; --acento:#f87171; }
body.sinsenal { --fondo:#27272a; --acento:#a1a1aa; }
* { box-sizing:border-box; }
body { margin:0; background:var(--fondo); color:#fff; font:20px/1.3 system-ui,sans-serif; transition:background .4s; }
main { max-width:640px; margin:0 auto; padding:12px 16px 24px; }
header { display:flex; justify-content:space-between; align-items:baseline; }
h1 { font-size:1.1rem; margin:0; opacity:.9; }
#nota { font-size:.8rem; opacity:.8; }
section { margin:14px 0; }
#estado { background:rgba(0,0,0,.3); border-left:10px solid var(--acento); padding:12px 16px; border-radius:8px; }
#palabra { font-size:2.4rem; font-weight:800; color:var(--acento); letter-spacing:.05em; }
#texto { font-size:1.2rem; }
.et { font-size:.85rem; text-transform:uppercase; opacity:.8; }
#eta { font-size:5rem; font-weight:800; font-variant-numeric:tabular-nums; line-height:1.1; }
#eta.chico { font-size:2.2rem; }
.par { display:grid; grid-template-columns:1fr 1fr; gap:12px; }
.val { font-size:1.8rem; font-weight:700; }
canvas { width:100%; height:180px; background:rgba(0,0,0,.3); border-radius:8px; display:block; }
body.rojo #estado { animation:pp 1s infinite; }
@keyframes pp { 50% { opacity:.6; } }
footer { margin-top:16px; font-size:.8rem; opacity:.9; }
button, footer a { margin-left:8px; font-size:.9rem; color:#fff; background:rgba(0,0,0,.4); border:1px solid #fff6; padding:4px 10px; border-radius:6px; text-decoration:none; }
</style>
</head>
<body class="sinsenal">
<main>
  <header><h1>Guardián Tsáchila</h1><span id="nota"></span></header>
  <section id="estado"><div id="palabra">—</div><div id="texto">Esperando datos…</div></section>
  <section><div class="et">Tiempo para el nivel crítico</div><div id="eta">--:--</div></section>
  <section class="par">
    <div><div class="et">Nivel del agua</div><div class="val"><span id="nivel">--</span> cm</div></div>
    <div><div class="et">Sube a</div><div class="val"><span id="vel">--</span> cm/min</div></div>
  </section>
  <section><div class="et">Lluvia</div><div class="val" id="lluvia">--</div></section>
  <canvas id="grafico"></canvas>
  <section id="net" class="et">Internet: …</section>
  <footer id="sim" hidden>Modo simulación (datos falsos) <button id="reiniciar">Reiniciar</button> <a href="./">Salir</a></footer>
</main>
<script>
const SIN_SENAL_MS = 6000;   // sin paquetes durante este tiempo => "nodo sin señal"
const MAX_PUNTOS = 60;
const TEXTO = {
  verde:    ['SEGURO', 'Sin peligro por ahora'],
  amarillo: ['ATENCIÓN', 'El río está subiendo. Prepárense'],
  rojo:     ['PELIGRO', '¡Alejarse del río y subir a zona alta!'],
};
const $ = (id) => document.getElementById(id);
let ultimo = null, ultimoMs = 0, historial = [];

// Misma regla de estados que el nodo (se usa solo en la simulación)
const CRITICO_SIM = 60;
const estadoDe = (eta) => eta < 0 ? 'verde' : eta < 10 ? 'rojo' : eta < 30 ? 'amarillo' : 'verde';
function lecturaSim(nivel, vel) {
  const eta = nivel >= CRITICO_SIM ? 0 : (vel > 0.05 ? (CRITICO_SIM - nivel) / vel : -1);
  return { nodo: 1, nivel_cm: +nivel.toFixed(1), velocidad_cm_min: +vel.toFixed(1), eta_min: eta < 0 ? -1 : +eta.toFixed(1), estado: estadoDe(eta), lluvia_pct: Math.min(100, Math.round(vel * 15)) };
}

function pintar() {
  const sinSenal = !ultimo || Date.now() - ultimoMs > SIN_SENAL_MS;
  document.body.className = sinSenal ? 'sinsenal' : ultimo.estado;
  if (sinSenal) {
    $('palabra').textContent = 'NODO SIN SEÑAL';
    $('texto').textContent = ultimo ? 'No llegan datos del sensor del río' : 'Esperando datos…';
    $('eta').textContent = '--:--'; $('eta').className = '';
    return;
  }
  const [p, t] = TEXTO[ultimo.estado] || ['?', ''];
  $('palabra').textContent = p; $('texto').textContent = t;
  $('nivel').textContent = ultimo.nivel_cm.toFixed(1);
  $('vel').textContent = Math.max(0, ultimo.velocidad_cm_min).toFixed(1);
  const ll = ultimo.lluvia_pct;
  $('lluvia').textContent = ll === undefined ? '--' : ll >= 30 ? '🌧️ Lloviendo (' + ll + '%)' : 'Seco (' + ll + '%)';
  const e = $('eta');
  if (ultimo.eta_min < 0) { e.textContent = 'No sube'; e.className = 'chico'; }
  else if (ultimo.eta_min === 0) { e.textContent = '¡YA!'; e.className = ''; }
  else {   // cuenta regresiva: ETA del último paquete menos lo transcurrido
    const s = Math.max(0, Math.round(ultimo.eta_min * 60 - (Date.now() - ultimoMs) / 1000));
    e.textContent = String(Math.floor(s / 60)).padStart(2, '0') + ':' + String(s % 60).padStart(2, '0'); e.className = '';
  }
}

function graficar() {
  const c = $('grafico'), r = devicePixelRatio || 1;
  c.width = c.clientWidth * r; c.height = c.clientHeight * r;
  const g = c.getContext('2d'); g.scale(r, r);
  const w = c.clientWidth, h = c.clientHeight, m = 24;
  g.fillStyle = '#fff9'; g.font = '12px sans-serif';
  if (historial.length < 2) { g.fillText('Nivel (cm): esperando lecturas…', m, h / 2); return; }
  const min = Math.min(...historial), max = Math.max(...historial, min + 1);
  const x = (i) => m + i * (w - 2 * m) / (MAX_PUNTOS - 1), y = (v) => h - m - (v - min) / (max - min) * (h - 2 * m);
  g.strokeStyle = getComputedStyle(document.body).getPropertyValue('--acento'); g.lineWidth = 3;
  g.beginPath(); historial.forEach((v, i) => i ? g.lineTo(x(i), y(v)) : g.moveTo(x(i), y(v))); g.stroke();
  g.fillText(max.toFixed(1) + ' cm', 4, 14); g.fillText(min.toFixed(1) + ' cm', 4, h - 6);
}

function recibir(d) {
  ultimo = d; ultimoMs = Date.now();
  historial.push(d.nivel_cm); if (historial.length > MAX_PUNTOS) historial.shift();
  pintar(); graficar();
}

// Indicador del internet del gateway. Se apaga y enciende con el pulsador físico del gateway (GPIO33).
async function net() {
  try {
    const j = await (await fetch('/internet')).json();
    $('net').textContent = !j.internet ? 'Internet: APAGADO (modo sin internet)' : j.conectado ? 'Internet: conectado' : 'Internet: sin conexión';
  } catch (_) { /* sin conexión con el gateway */ }
}

if (new URLSearchParams(location.search).has('sim')) {   // modo simulación: datos falsos, sin hardware
  $('net').hidden = true; $('sim').hidden = false; $('nota').textContent = 'SIMULACIÓN';
  let nivel, vel;
  const reiniciar = () => { nivel = 20; vel = 0.8; historial = []; };
  reiniciar(); $('reiniciar').onclick = reiniciar;
  const paso = () => { vel = Math.min(vel + 0.02, 6); nivel += vel / 60; recibir(lecturaSim(nivel, vel)); if (nivel > CRITICO_SIM + 5) reiniciar(); };
  paso(); setInterval(paso, 1000);
} else {
  net(); setInterval(net, 5000);
  const conectar = () => {
    const ws = new WebSocket('ws://' + location.host + '/ws');
    ws.onmessage = (e) => { try { recibir(JSON.parse(e.data)); } catch (_) { /* paquete roto: se ignora */ } };
    ws.onclose = () => setTimeout(conectar, 2000);
  };
  conectar();
}
setInterval(pintar, 500);
addEventListener('resize', graficar);
</script>
</body>
</html>
)rawliteral";
