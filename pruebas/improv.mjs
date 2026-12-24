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
process.exit(0);
