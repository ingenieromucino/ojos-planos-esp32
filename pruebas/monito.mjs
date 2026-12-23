// Prueba la logica y el dibujo usando el mismo WebAssembly del simulador.
import assert from "node:assert";
import { readFileSync } from "node:fs";
const bytes = readFileSync("web/monito.wasm");
const make = async () => (await WebAssembly.instantiate(bytes, {})).instance.exports;
const view = (e, p) => Buffer.from(e.memory.buffer, p, 320 * 240 * 4);

const e = await make();
e.iniciar(5);
let t = 1000;
const run = (ms, down = 0) => { for (const end = t + ms; t < end; t += 16) { e.boton(down, t); e.cuadro(t); } };
e.reloj(1, 12, 0, 3, 23, 12);
run(200);
assert.equal(e.pantalla(), 0);
run(150, 1); run(100);
assert.equal(e.pantalla(), 1);
run(150, 1); run(100);
assert.equal(e.pantalla(), 0);
run(16, 1); run(200);
assert.equal(e.pantalla(), 0);
console.log("ok   BOOT corto cambia de pantalla y se ignoran los rebotes");
for (const want of [1, 2, 3, 4, 0]) {
  run(900, 1); assert.notEqual(e.emocion(), want);
  run(2000, 1); assert.equal(e.emocion(), want);
  run(100); assert.equal(e.pantalla(), 0);
}
console.log("ok   BOOT 1 segundo recorre las 5 emociones, una por pulsacion");
run(31000);
for (let h = 0; h < 24; h++) {
  e.reloj(1, h, 0, 3, 23, 12); run(32);
  const night = h >= 23 || h < 7;
  assert.equal(e.brillo() < 50, night, `brillo a las ${h}`);
  if (h >= 12) assert.equal(e.emocion(), night ? 4 : 0);
}
e.reloj(0, 0, 0, 0, 1, 1); run(32);
assert.ok(e.brillo() > 50);
console.log("ok   de 11 pm a 7 am: menos brillo y sueño; sin hora no aplica");
e.reloj(1, 23, 30, 3, 23, 12); run(100); assert.equal(e.emocion(), 4);
run(1100, 1); run(100); assert.equal(e.emocion(), 0);
run(31000); assert.equal(e.emocion(), 4);
console.log("ok   de noche la emocion elegida dura 30 s y vuelve el sueño");

// Dibujar solo lo que cambia debe dar lo mismo que redibujar todo (sin rastros)
const a = await make(), b = await make();
for (const x of [a, b]) x.iniciar(99), x.wifi(2), x.reloj(1, 12, 0, 3, 23, 12);
for (let i = 0, ms = 1; i < 2500; i++, ms += 16) {
  if (i % 400 === 399) for (const x of [a, b]) x.ponerEmocion(((i / 400) | 0) % 5);
  b.ponerPantalla(0);
  const pa = a.cuadro(ms), pb = b.cuadro(ms);
  if (i % 5 === 0) assert.ok(view(a, pa).equals(view(b, pb)), `rastro en el cuadro ${i}`);
}
console.log("ok   2500 cuadros sin rastros ni basura en pantalla");
