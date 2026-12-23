// El simulador corre el mismo codigo C++ de la placa, compilado a WebAssembly.
const $ = (s) => document.querySelector(s);
const PIEL = ["#35B5A4", "#FFC043", "#A993EC", "#EC5B4B", "#3A4A82"];
const URL_CLIMA = "https://api.open-meteo.com/v1/forecast?latitude=20.7236&longitude=-103.3848" +
  "&current=temperature_2m,weather_code,is_day&daily=temperature_2m_max,temperature_2m_min,precipitation_probability_max" +
  "&timezone=America%2FMexico_City&forecast_days=1";
const DIAS = ["Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"];
const formato = new Intl.DateTimeFormat("en-US", { timeZone: "America/Mexico_City", hourCycle: "h23",
  hour: "numeric", minute: "numeric", weekday: "short", day: "numeric", month: "numeric" });

async function iniciar() {
  const respuesta = await fetch("monito.wasm");
  if (!respuesta.ok) throw new Error("monito.wasm: " + respuesta.status);
  const { instance } = await WebAssembly.instantiate(await respuesta.arrayBuffer(), {});
  const m = instance.exports;
  const lienzo = $("#pantalla"), ctx = lienzo.getContext("2d"), boot = $("#boot"), hero = $("#hero");
  m.iniciar(crypto.getRandomValues(new Uint32Array(1))[0]);
  m.wifi(2);
  m.clima(1, 24, 28, 12, 10, 2, 1);
  let notaClima = "Clima de ejemplo.";

  let forzarNoche = null, abajo = false, antes = "";
  function reloj() {
    const p = Object.fromEntries(formato.formatToParts(new Date()).map((x) => [x.type, x.value]));
    // La casilla empieza segun la hora real; si se cambia, la hora es simulada
    const hora = Number(p.hour), noche = hora >= 23 || hora < 7;
    if (forzarNoche === null) $("#noche").checked = forzarNoche = noche;
    const h = forzarNoche === noche ? hora : forzarNoche ? 23 : 12;
    $("#nota-clima").textContent = (h === hora ? "Hora real de Zapopan. " : "Hora simulada. ") + notaClima;
    m.reloj(1, h, Number(p.minute), DIAS.indexOf(p.weekday), Number(p.day), Number(p.month));
  }
  $("#noche").addEventListener("change", (e) => { forzarNoche = e.target.checked; m.dormir(); reloj(); });
  reloj();
  setInterval(reloj, 1000);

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

  function cuadro(ms) {
    const t = Math.floor(ms) + 1;
    m.boton(abajo ? 1 : 0, t);
    const p = m.cuadro(t);
    ctx.putImageData(new ImageData(new Uint8ClampedArray(m.memory.buffer, p, 320 * 240 * 4), 320, 240), 0, 0);
    boot.classList.toggle("abajo", abajo);
    const estado = [m.pantalla(), m.emocion(), m.brillo()].join();
    if (estado !== antes) {
      antes = estado;
      document.querySelectorAll("[data-pantalla]").forEach((b) => b.setAttribute("aria-pressed", +b.dataset.pantalla === m.pantalla()));
      document.querySelectorAll("[data-emocion]").forEach((b) => b.setAttribute("aria-pressed", +b.dataset.emocion === m.emocion()));
      hero.style.background = PIEL[m.emocion()];
      hero.classList.toggle("oscuro", m.emocion() === 4);
      lienzo.style.filter = m.brillo() < 100 ? "brightness(.62)" : "";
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
