import { sector, limpiar } from "./nombre.js";
import { placa, alCambiar } from "./placa.js";
// El simulador corre el mismo codigo C++ de la placa, compilado a WebAssembly.
const $ = (s) => document.querySelector(s);
const URL_CLIMA = "https://api.open-meteo.com/v1/forecast?latitude=20.7236&longitude=-103.3848" +
  "&current=temperature_2m,weather_code,is_day&daily=temperature_2m_max,temperature_2m_min,precipitation_probability_max,weather_code" +
  "&timezone=America%2FMexico_City&forecast_days=2";
const DIAS = ["Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"];
const formato = new Intl.DateTimeFormat("en-US", { timeZone: "America/Mexico_City", hourCycle: "h23",
  hour: "numeric", minute: "numeric", weekday: "short", day: "numeric", month: "numeric", year: "numeric" });

async function cargar(archivo) {
  const respuesta = await fetch(archivo);
  if (!respuesta.ok) throw new Error(archivo + ": " + respuesta.status);
  return (await WebAssembly.instantiate(await respuesta.arrayBuffer(), {})).instance.exports;
}

// Las mismas voces de la placa, por la bocina de la computadora
let audio = null;
function sonar(m, cual) {
  if (!cual || !audio || audio.state !== "running" || !m.decir(cual)) return;
  const trozos = [];
  while (m.hablando() && trozos.length < 60) trozos.push(new Int16Array(m.memory.buffer, m.oir(), 1600).slice());
  const b = audio.createBuffer(1, trozos.length * 1600, 16000), datos = b.getChannelData(0), fuerza = m.volumen() * 0.2;
  trozos.forEach((t, i) => t.forEach((v, k) => { datos[i * 1600 + k] = (v / 32768) * fuerza; }));
  const fuente = audio.createBufferSource();
  fuente.buffer = b;
  fuente.connect(audio.destination);
  fuente.start();
}

async function iniciar() {
  let actual = placa(), m = await cargar(actual.wasm);
  const lienzo = $("#pantalla"), ctx = lienzo.getContext("2d"), boot = $("#boot");
  let clima = [1, 24, 28, 12, 10, 2, 1], manana = [26, 11, 40, 3];
  const preparar = (disfraz) => {
    lienzo.width = m.ancho(), lienzo.height = m.alto();
    m.iniciar(crypto.getRandomValues(new Uint32Array(1))[0]);
    m.wifi(2);
    m.disfraz(disfraz);
    // Codigo de ejemplo: el de la placa abre su propia pagina
    new TextEncoder().encodeInto("https://ingenieromucino.github.io/ojos-planos-esp32/", new Uint8Array(m.memory.buffer, m.texto(), 256));
    m.enlace();
    m.clima(...clima);
    m.clima2(...manana);
  };
  preparar(0);  // en la pagina empieza normal; el disfraz se elige en la lista
  let notaClima = "Clima de ejemplo.";

  let forzarNoche = null, abajo = false, antes = "";
  function reloj() {
    const p = Object.fromEntries(formato.formatToParts(new Date()).map((x) => [x.type, x.value]));
    // La casilla empieza segun la hora real; si se cambia, la hora es simulada
    const hora = Number(p.hour), noche = hora >= 23 || hora < 7;
    if (forzarNoche === null) $("#noche").checked = forzarNoche = noche;
    const h = forzarNoche === noche ? hora : forzarNoche ? 23 : 12;
    $("#nota-clima").textContent = (h === hora ? "Hora real de Zapopan. " : "Hora simulada. ") + notaClima;
    m.anio(Number(p.year));
    m.reloj(1, h, Number(p.minute), DIAS.indexOf(p.weekday), Number(p.day), Number(p.month));
  }
  $("#noche").addEventListener("change", (e) => { forzarNoche = e.target.checked; m.dormir(); reloj(); });
  reloj();
  setInterval(reloj, 1000);

  $("#disfraz").addEventListener("change", (e) => { m.disfraz(+e.target.value); m.ponerPantalla(0); });

  $("#pila").addEventListener("change", (e) => { m.pila(+e.target.value); m.ponerPantalla(e.target.value === "3560" ? 0 : 8); });

  // Cambio de placa: el mismo monito, con lo que ya se habia elegido
  alCambiar(async () => {
    const nueva = placa();
    try {
      const otro = await cargar(nueva.wasm);
      if (placa().id !== nueva.id) return;  // ya eligio otra mientras cargaba
      const disfraz = m.disfrazElegido();
      actual = nueva, m = otro, puntos = [], dedo = null;
      preparar(disfraz);
      m.pila(+$("#pila").value);
      reloj();
      if ($("#nombre").value) nombrar();
    } catch (e) { fallo(e); }
  });

  // El dedo, en pixeles de la pantalla simulada
  // Se guardan todos los puntos: en un cuadro lento caben varios, o el toque completo
  let puntos = [], dedo = null, apretado = false;
  const tocar = (e) => {
    const r = lienzo.getBoundingClientRect();
    puntos.push([(e.clientX - r.left) / r.width * m.ancho(), (e.clientY - r.top) / r.height * m.alto()].map(Math.floor));
  };
  lienzo.addEventListener("pointerdown", (e) => {
    if (actual.id !== "touch" || e.button) return;
    audio ??= new AudioContext();
    audio.resume();
    lienzo.setPointerCapture(e.pointerId);
    apretado = true;
    tocar(e);
  });
  lienzo.addEventListener("pointermove", (e) => { if (apretado) tocar(e); });
  for (const ev of ["pointerup", "pointercancel"]) lienzo.addEventListener(ev, () => { if (apretado) apretado = false, puntos.push(null); });

  let espera = 0;
  const nombrar = () => {
    new Uint8Array(m.memory.buffer, m.sectorNombre(), 34).set(sector($("#nombre").value).subarray(0, 34));
    m.ponerPantalla(0);
    m.nombrar(1);
  };
  $("#nombre").addEventListener("input", (e) => {
    if (!e.isComposing) { const t = limpiar(e.target.value); if (t !== e.target.value) e.target.value = t; }
    clearTimeout(espera);
    espera = setTimeout(nombrar, 500);
  });

  const soltar = () => { abajo = false; };
  boot.addEventListener("pointerdown", (e) => { boot.setPointerCapture(e.pointerId); abajo = true; });
  for (const ev of ["pointerup", "pointercancel", "blur"]) boot.addEventListener(ev, soltar);
  boot.addEventListener("keydown", (e) => { if (e.key === " " || e.key === "Enter") { e.preventDefault(); abajo = true; } });
  boot.addEventListener("keyup", soltar);
  boot.addEventListener("contextmenu", (e) => e.preventDefault());
  $("#pantallas").addEventListener("click", (e) => { if (e.target.dataset.pantalla) m.ponerPantalla(+e.target.dataset.pantalla); });
  $("#emociones").addEventListener("click", (e) => {
    if (e.target.dataset.emocion) { m.ponerEmocion(+e.target.dataset.emocion); m.ponerPantalla(0); }
  });

  // Movimientos de ejemplo: la gravedad que sentiria la placa en cada instante (segundos)
  const MOVIMIENTOS = {
    sacudir: [1.6, (s) => [Math.sin(s * 28) * 2, 1 + Math.sin(s * 23) * 0.8, 0]],
  };
  let movimiento = null, desde = 0;
  $("#movimientos").addEventListener("click", (e) => {
    if (e.target.dataset.movimiento) movimiento = MOVIMIENTOS[e.target.dataset.movimiento], desde = performance.now();
  });

  function cuadro(ms) {
    const t = Math.floor(ms) + 1;
    const s = Math.max(0, (ms - desde) / 1000);
    if (movimiento && s > movimiento[0]) movimiento = null;
    m.mover(...(movimiento ? movimiento[1](s) : [0, 1, 0]), t);
    m.boton(abajo ? 1 : 0, t);
    if (actual.id === "touch") {
      for (dedo of puntos.length ? puntos : [dedo]) m.tocar(dedo ? 1 : 0, ...(dedo ?? [0, 0]), t);
      puntos = [];
      sonar(m, m.sonido());
    }
    const p = m.cuadro(t);
    ctx.putImageData(new ImageData(new Uint8ClampedArray(m.memory.buffer, p, m.ancho() * m.alto() * 4), m.ancho(), m.alto()), 0, 0);
    boot.classList.toggle("abajo", abajo);
    const estado = [m.pantalla(), m.emocion(), m.brillo(), m.disfrazElegido()].join();
    if (estado !== antes) {
      antes = estado;
      $("#disfraz").value = m.disfrazElegido();
      document.querySelectorAll("[data-pantalla]").forEach((b) => b.setAttribute("aria-pressed", +b.dataset.pantalla === m.pantalla()));
      document.querySelectorAll("[data-emocion]").forEach((b) => b.setAttribute("aria-pressed", +b.dataset.emocion === m.emocion()));
      lienzo.style.filter = m.brillo() < 100 ? "brightness(.62)" : m.brillo() < 200 ? "brightness(.8)" : "";
    }
    requestAnimationFrame(cuadro);
  }
  requestAnimationFrame(cuadro);

  try {
    const r = await fetch(URL_CLIMA);
    if (!r.ok) throw new Error("clima " + r.status);
    const d = await r.json(), c = d.current, h = d.daily;
    clima = [1, Math.round(c.temperature_2m), Math.round(h.temperature_2m_max[0]), Math.round(h.temperature_2m_min[0]),
      h.precipitation_probability_max[0] ?? 0, c.weather_code, c.is_day];
    manana = [Math.round(h.temperature_2m_max[1]), Math.round(h.temperature_2m_min[1]),
      h.precipitation_probability_max[1] ?? 0, h.weather_code[1]];
    m.clima(...clima);
    m.clima2(...manana);
    notaClima = "Clima real de Open‑Meteo.";
  } catch {
    notaClima = "El clima es de ejemplo: Open‑Meteo no respondió.";
  }
}
function fallo(e) {
  console.error(e);
  $("#pantalla").hidden = true;
  $("#sin-simulador").hidden = false;
}
iniciar().catch(fallo);
