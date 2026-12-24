// El SDK real de Improv (el mismo que usa ESP Web Tools) contra src/red.cpp.
import assert from "node:assert";
import { spawn } from "node:child_process";
import { mkdtempSync, readFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { Readable, Writable } from "node:stream";
import { createRequire } from "node:module";
globalThis.CustomEvent ??= class extends Event { constructor(t, o) { super(t); this.detail = o?.detail; } };
const { ImprovSerial } = await import(process.argv[3]);

const nvs = mkdtempSync(tmpdir() + "/nvs-");
const quiet = { log() {}, debug() {}, error() {} };
function board() {
  const p = spawn(process.argv[2], { env: { ...process.env, NVS: nvs, CLIMA: "pruebas/clima.json" } });
  p.log = "";
  p.stderr.on("data", (d) => (p.log += d));
  return [p, new ImprovSerial({ readable: Readable.toWeb(p.stdout), writable: Writable.toWeb(p.stdin) }, quiet)];
}
const wait = (ms) => new Promise((r) => setTimeout(r, ms));

let [proc, c] = board();
const info = await c.initialize(3000);
assert.deepEqual([info.firmware, info.version, info.chipFamily], ["Monito", "1.2.3", "ESP32-S3"]);
assert.equal(c.state, 2);
console.log("ok   la pagina reconoce la placa sin configurar");

const nets = await c.scan();
assert.deepEqual(nets, [{ name: "Cafetería ñ", rssi: -50, secured: false }, { name: "Casa", rssi: -40, secured: true }]);
console.log("ok   lista de redes, sin repetidas y con acentos");

await assert.rejects(c.requestNetworkState());
console.log("ok   comando desconocido se rechaza sin trabarse");

await assert.rejects(c.provision("Casa", "equivocada"));
assert.throws(() => readFileSync(nvs + "/pass"));
console.log("ok   clave incorrecta: avisa y no guarda nada");

await c.provision("Casa", "secreta123");
assert.equal(c.state, 4);
assert.equal(readFileSync(nvs + "/pass", "utf8"), "secreta123");
console.log("ok   clave correcta: conecta y guarda");
await wait(900);
assert.match(proc.log, /CLIMA 18 25 8 12 2 1 MANANA 1 23 9 65 61/);
console.log("ok   lee el clima de Open-Meteo");
proc.kill();

[proc, c] = board();
await wait(1800);
await c.initialize(3000);
assert.equal(c.state, 4);
console.log("ok   al reiniciar se conecta solo con el WiFi guardado");
proc.kill();

// Lo mismo con la seccion de WiFi de la pagina (web/wifi.js)
const { Placa } = await import("../web/wifi.js");
const nvs2 = mkdtempSync(tmpdir() + "/nvs-");
const p2 = spawn(process.argv[2], { env: { ...process.env, NVS: nvs2, CLIMA: "pruebas/clima.json" } });
p2.stderr.resume();
const placa = new Placa({ readable: Readable.toWeb(p2.stdout), writable: Writable.toWeb(p2.stdin) });
assert.equal(await placa.saludar(), 2);
assert.deepEqual(await placa.redes(), [{ nombre: "Casa", senal: -40, clave: true }, { nombre: "Cafetería ñ", senal: -50, clave: false }]);  // mejor señal primero
await assert.rejects(placa.conectar("Casa", "equivocada"), /rechazo/);
assert.throws(() => readFileSync(nvs2 + "/pass"));
await placa.conectar("Casa", "secreta123");
assert.equal(readFileSync(nvs2 + "/pass", "utf8"), "secreta123");
assert.equal((await placa.redes()).length, 2);
placa.bytes = [];
let oido = null;
placa.oir = (...x) => (oido = x);
placa.bytes.push(...new TextEncoder().encode("Vivo: 60 IMPR cuadros\nI"), 73, 77, 80, 82, 79, 86, 1, 1, 1, 4, (73 + 77 + 80 + 82 + 79 + 86 + 7) & 255);
placa.separar();
assert.deepEqual(oido, ["estado", 4]);
p2.kill();
console.log("ok   la seccion de WiFi de la pagina: redes, clave incorrecta y correcta");
process.exit(0);
