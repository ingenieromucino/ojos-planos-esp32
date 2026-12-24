// Controla al monito por la red, como lo hace la pagina que abre el codigo QR.
import assert from "node:assert/strict";
import { spawn } from "node:child_process";
import { mkdtempSync, readFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { createInterface } from "node:readline";
import { connect } from "node:net";

const PUERTO = "8137", BASE = `http://127.0.0.1:${PUERTO}`;
const NVS = mkdtempSync(`${tmpdir()}/monito-`);
let placa, ultimo, errores;
function encender() {
  placa = spawn(process.argv[2], { env: { ...process.env, NVS, PUERTO } });
  ultimo = {}, errores = "";
  placa.stderr.on("data", (d) => errores += d);
  createInterface(placa.stdout).on("line", (l) => { ultimo = JSON.parse(l); });
}
const espera = (ms) => new Promise((r) => setTimeout(r, ms));
async function hasta(que, texto) {
  for (let i = 0; i < 160; i++) { if (que(ultimo)) return ultimo; await espera(25); }
  assert.fail(`${texto}: ${JSON.stringify(ultimo)}`);
}
const boton = async (ms) => { placa.stdin.write(`boton ${ms}\n`); await espera(ms + 120); };
const pedir = (orden, clave) => fetch(BASE + "/api", { method: orden ? "POST" : "GET", headers: clave ? { "X-Clave": clave } : {},
  body: orden && (typeof orden === "string" ? orden : JSON.stringify(orden)) });

try {
  encender();
  let clave = (await hasta((u) => u.liga, "no hay liga")).liga.match(/^http:\/\/127\.0\.0\.1\/#([a-z2-9]{12})$/)[1];

  const pagina = await fetch(BASE + "/");
  assert.equal(await pagina.text(), readFileSync("src/comun/celular.html", "utf8"));
  assert.match(pagina.headers.get("content-security-policy"), /frame-ancestors 'none'/);
  for (const mala of [undefined, "x", "a".repeat(12), clave.slice(0, 11), clave + "a", "z".repeat(300)]) {
    assert.equal((await pedir(null, mala)).status, 403);
    assert.equal((await pedir({ ojos: 5 }, mala)).status, 403);
  }
  assert.equal(ultimo.ojos, 0);
  console.log("ok   celular: sin la clave del QR no se puede ver ni cambiar nada");

  const mandar = async (orden) => { const r = await pedir(orden, clave); assert.equal(r.status, 200); return r.json(); };
  await mandar({ pantalla: 9 }); await hasta((u) => u.pantalla === 9, "pantalla");
  assert.equal((await pedir(null, clave)).status, 200);
  await hasta((u) => u.pantalla === 0 && u.emocion === 1, "no recibio al celular");
  const s = await mandar({ ojos: 4, disfraz: 2, recordar: 60, cumple: [2, 29], cuenta: [12, 24], nombre: "  José  Ñoño 🌮 " });
  assert.deepEqual([s.ojos, s.disfraz, s.recordar, s.cumple, s.cuenta, s.nombre], [4, 2, 60, [2, 29], [12, 24], "José Ñoño"]);
  assert.match(errores, /GUARDADO José Ñoño/);
  assert.equal((await mandar({ nombre: "Ñañañañañañañaña" })).nombre, "Ñañañañañaña");
  assert.equal((await mandar({ nombre: "" })).nombre, "");
  assert.equal((await mandar({ concentrar: true })).fase, 1); assert.equal(ultimo.pantalla, 2);
  const c = await mandar({ concentrar: true }); assert.ok(c.faltan > 1490 && c.faltan <= 1500);
  assert.equal((await mandar({ concentrar: false })).fase, 0);
  await mandar({ mensaje: "Compré <b>tacos</b> \"ya\" 🌮" }); await hasta((u) => u.aviso, "mensaje");
  assert.equal(ultimo.mensaje, "Compré <b>tacos</b> \"ya\"");
  await boton(100); await hasta((u) => !u.aviso, "BOOT no quito el mensaje");
  await mandar({ emocion: 3 }); await hasta((u) => u.emocion === 3 && u.pantalla === 0, "emocion");
  console.log("ok   celular: mensaje, emocion, pantalla, ajustes, nombre y concentracion");

  // Datos absurdos: ni se caen ni cambian nada
  const antes = JSON.stringify(await mandar({}));
  for (const basura of [{ ojos: 99, disfraz: -4, recordar: 7, pantalla: 10, emocion: 5 }, { ojos: "3", nombre: 5, mensaje: [1], concentrar: "si" },
    { ojos: 1e99, recordar: 2 ** 40, cumple: 4, cuenta: "x" }])
    assert.equal(JSON.stringify(await mandar(basura)), antes);
  assert.deepEqual((await mandar({ cumple: [2, 31], cuenta: [[], {}] })).cumple, [0, 0]);
  for (const [cuerpo, estado] of [["{", 400], ["[1]", 400], ["x".repeat(1025), 413]]) assert.equal((await pedir(cuerpo, clave)).status, estado);
  await new Promise((r) => { const k = connect(+PUERTO, "127.0.0.1", () => k.write(`POST /api HTTP/1.1\r\nX-Clave: ${clave}\r\nContent-Length: 50\r\n\r\n{"ojos":`)); k.on("close", r).resume(); });
  assert.equal((await mandar({ ojos: 6 })).ojos, 6);
  console.log("ok   celular: datos absurdos o a medias no lo tiran ni cambian nada");

  placa.kill(); encender();
  assert.ok((await hasta((u) => u.liga, "sin liga al reiniciar")).liga.endsWith(clave));
  await mandar({ pantalla: 9 }); await boton(1200);
  await hasta((u) => u.liga && !u.liga.endsWith(clave), "BOOT no cambio la clave");
  assert.equal((await pedir(null, clave)).status, 403);
  clave = ultimo.liga.slice(-12); assert.equal((await pedir(null, clave)).status, 200);
  placa.stdin.write("wifi 0\n"); await hasta((u) => !u.liga, "sin WiFi sigue el codigo");
  placa.stdin.write("wifi 1\n"); await hasta((u) => u.liga, "no regreso el codigo");
  console.log("ok   celular: la clave se conserva al reiniciar y se cambia con BOOT");
} finally { placa.kill(); }
