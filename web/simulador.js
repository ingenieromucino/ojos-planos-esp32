import { sector, limpiar } from "./nombre.js";
// El simulador corre el mismo codigo C++ de la placa, compilado a WebAssembly.
const $ = (s) => document.querySelector(s);
const URL_CLIMA = "https://api.open-meteo.com/v1/forecast?latitude=20.7236&longitude=-103.3848" +
  "&current=temperature_2m,weather_code,is_day&daily=temperature_2m_max,temperature_2m_min,precipitation_probability_max,weather_code" +
  "&timezone=America%2FMexico_City&forecast_days=2";
const DIAS = ["Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"];
const formato = new Intl.DateTimeFormat("en-US", { timeZone: "America/Mexico_City", hourCycle: "h23",
  hour: "numeric", minute: "numeric", weekday: "short", day: "numeric", month: "numeric", year: "numeric" });

async function iniciar() {
  const respuesta = await fetch("monito.wasm");
  if (!respuesta.ok) throw new Error("monito.wasm: " + respuesta.status);
  const { instance } = await WebAssembly.instantiate(await respuesta.arrayBuffer(), {});
  const m = instance.exports;
  const lienzo = $("#pantalla"), ctx = lienzo.getContext("2d"), boot = $("#boot");
  m.iniciar(crypto.getRandomValues(new Uint32Array(1))[0]);
  m.wifi(2);
  m.disfraz(0);  // en la pagina empieza normal; el disfraz se elige en la lista
  // Codigo de ejemplo: el de la placa abre su propia pagina
  new TextEncoder().encodeInto("https://ingenieromucino.github.io/ojos-planos-esp32/", new Uint8Array(m.memory.buffer, m.texto(), 256));
  m.enlace();
  m.clima(1, 24, 28, 12, 10, 2, 1);
  m.clima2(26, 11, 40, 3);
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
    const p = m.cuadro(t);
    ctx.putImageData(new ImageData(new Uint8ClampedArray(m.memory.buffer, p, 320 * 240 * 4), 320, 240), 0, 0);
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
    m.clima(1, Math.round(c.temperature_2m), Math.round(h.temperature_2m_max[0]), Math.round(h.temperature_2m_min[0]),
      h.precipitation_probability_max[0] ?? 0, c.weather_code, c.is_day);
    m.clima2(Math.round(h.temperature_2m_max[1]), Math.round(h.temperature_2m_min[1]),
      h.precipitation_probability_max[1] ?? 0, h.weather_code[1]);
    notaClima = "Clima real de Open‑Meteo.";
  } catch {
    notaClima = "El clima es de ejemplo: Open‑Meteo no respondió.";
  }
}
iniciar().catch((e) => {
  console.error(e);
  $("#pantalla").hidden = true;
  $("#sin-simulador").hidden = false;
});
