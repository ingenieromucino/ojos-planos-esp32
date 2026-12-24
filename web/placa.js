// Que placa eligio la persona: cambia el simulador, el programa que se instala y los textos.
export const PLACAS = {
  lcd2: { wasm: "monito.wasm", manifiesto: "manifest.json", firmware: "monito" },
  touch: { wasm: "monito-redondo.wasm", manifiesto: "manifest-touch.json", firmware: "monito-touch" },
};
const valida = (p) => (Object.hasOwn(PLACAS, p ?? "") ? p : null);
const guardada = () => { try { return localStorage.getItem("placa"); } catch { return null; } };
let actual = valida(new URLSearchParams(location.search).get("placa")) ?? valida(guardada()) ?? "lcd2";
const oyentes = [];

const pintar = () => {
  // Lo que lleva data-solo aparece nada mas con esa placa
  document.querySelectorAll("[data-solo]").forEach((e) => { e.hidden = e.dataset.solo !== actual; });
  document.querySelectorAll("input[name=placa]").forEach((e) => { e.checked = e.value === actual; });
  document.querySelectorAll("a[data-con-placa]").forEach((e) => { e.search = "?placa=" + actual; });
  document.body.dataset.placa = actual;
};
export const placa = () => ({ id: actual, ...PLACAS[actual] });
export const alCambiar = (f) => { oyentes.push(f); };
document.querySelectorAll("input[name=placa]").forEach((e) => e.addEventListener("change", () => {
  if (!e.checked || !valida(e.value)) return;
  actual = e.value;
  try { localStorage.setItem("placa", actual); } catch { /* solo no se recuerda */ }
  pintar();
  oyentes.forEach((f) => f());
}));
pintar();
