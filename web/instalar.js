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
} catch { /* solo informativo */ }
