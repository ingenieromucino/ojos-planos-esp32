import { sector, limpiar, LUGAR } from "./nombre.js";
const movil = /Android|iPhone|iPad|Mobile/i.test(navigator.userAgent) || (navigator.maxTouchPoints > 1 && /Mac/.test(navigator.platform));
// ESP Web Tools tambien muestra el boton en otros navegadores; aqui solo se
// ofrece donde esta pensado: Chrome o Edge de computadora.
if (movil || !("serial" in navigator) || /Firefox/.test(navigator.userAgent)) {
  document.querySelector("#aviso-navegador").classList.add("mal");
  const boton = document.querySelector("esp-web-install-button");
  if (window.isSecureContext) boton.replaceWith(boton.querySelector("[slot=unsupported]"));
}
await import("./esp-web-tools/install-button.js");
try {
  const m = await (await fetch("manifest.json", { cache: "no-store" })).json();
  document.querySelector("#version").textContent = `Versión ${m.version}`;
  // Con nombre, el instalador recibe un manifiesto hecho aqui mismo, con un pedacito mas
  let viejas = [];
  const preparar = () => {
    const boton = document.querySelector("esp-web-install-button"), nombre = limpiar(campo.value).trim();
    viejas.forEach((u) => URL.revokeObjectURL(u));
    viejas = [];
    if (!boton) return;
    if (!nombre) { boton.manifest = "manifest.json"; return; }
    const pedazo = URL.createObjectURL(new Blob([sector(nombre)]));
    const build = m.builds[0];
    const nuevo = { ...m, version: `${m.version} (${nombre})`,
      builds: [{ ...build, parts: [...build.parts, { path: pedazo, offset: LUGAR }] }] };
    boton.manifest = URL.createObjectURL(new Blob([JSON.stringify(nuevo)], { type: "application/json" }));
    viejas = [pedazo, boton.manifest];
  };
  const campo = document.querySelector("#nombre");
  campo.addEventListener("input", preparar);
  preparar();
} catch { /* solo informativo */ }
