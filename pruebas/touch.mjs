// La version redonda: dedo, sonidos y dibujo, con el mismo codigo de la placa.
import assert from "node:assert";
import { readFileSync } from "node:fs";
const bytes = readFileSync("web/monito-redondo.wasm");
const make = async (hour = 12) => {
  const m = (await WebAssembly.instantiate(bytes, {})).instance.exports;
  m.iniciar(3), m.wifi(2), m.reloj(1, hour, 0, 3, 23, 9);
  let t = 1000;
  const heard = new Set();
  const go = (ms, at) => {
    for (const end = t + ms, from = t; t < end; t += 16) {
      const p = at && at((t - from) / ms);
      m.tocar(p ? 1 : 0, p ? p[0] | 0 : 0, p ? p[1] | 0 : 0, t);
      m.cuadro(t);
      heard.add(m.sonido());
    }
  };
  const swipe = (dx) => { go(200, (k) => [233 - dx / 2 + dx * k, 233]); go(100); };
  const tap = (x, y) => { go(90, () => [x, y]); go(100); };
  const hold = (x = 233, y = 420) => { go(1200, () => [x, y]); go(100); };
  go(100);
  return { m, go, swipe, tap, hold, heard };
};
const CARA = 0, POMODORO = 2, OJOS = 4, CUMPLE = 6, CELULAR = 9, SONIDO = 10;
const S = { CAMBIO: 2, FELIZ: 3, PIQUETE: 8, RONRONEO: 9, TERMINO: 10 };

{
  const { m, swipe, go } = await make();
  assert.deepEqual([m.ancho(), m.alto()], [466, 466]);
  for (let i = 1; i <= 11; i++) { swipe(-160); assert.equal(m.pantalla(), i % 11); }
  swipe(160); assert.equal(m.pantalla(), SONIDO); swipe(160); assert.equal(m.pantalla(), CELULAR);
  m.ponerPantalla(CARA); go(200, (k) => [233, 150 + 160 * k]); go(100); assert.equal(m.pantalla(), CARA);
  console.log("ok   deslizar cambia de pantalla en los dos sentidos; en vertical no");
}
{
  const { m, tap, go, heard } = await make();
  tap(154, 223); assert.ok(heard.has(S.PIQUETE)); assert.equal(m.emocion(), 0);
  tap(154, 223); tap(312, 223); assert.equal(m.emocion(), 3); go(4000); assert.equal(m.emocion(), 0);
  tap(154, 223); assert.equal(m.emocion(), 0);
  console.log("ok   un piquete en el ojo lo cierra; al tercero se enoja y se le pasa");
}
{
  const { m, hold, go, heard } = await make();
  go(400, () => [410, 223]); assert.ok(m.miradaX() > 0.7);
  go(100); m.ponerEmocion(0);
  go(3000, (k) => [233 + 80 * Math.sin(k * 25), 330]);
  assert.equal(m.emocion(), 1); assert.equal(m.pantalla(), CARA); assert.ok(heard.has(S.RONRONEO));
  go(3000); assert.equal(m.emocion(), 0); assert.equal(m.pantalla(), CARA);
  hold(); assert.equal(m.emocion(), 1); hold(); assert.equal(m.emocion(), 2);
  console.log("ok   sigue el dedo, ronronea al acariciarlo y dejar el dedo cambia la emoción");
}
{
  const { m, tap, hold, swipe, go, heard } = await make();
  m.ponerPantalla(OJOS); tap(233, 350); assert.equal(m.ojos(), 1);
  m.ponerPantalla(CUMPLE); tap(233, 233); tap(233, 233); hold(); swipe(160); hold();
  assert.equal(m.cumple(), 1031);  // septiembre, octubre; del 1 hacia atras al 31
  m.ponerPantalla(POMODORO); tap(233, 233); assert.equal(m.fase(), 1);
  tap(233, 233); assert.equal(m.fase(), 1); hold(); assert.equal(m.fase(), 0);
  tap(233, 233); go(25 * 60000 + 500); assert.ok(heard.has(S.TERMINO)); assert.equal(m.avisando(), 1);
  tap(233, 233); assert.equal(m.avisando(), 0); assert.equal(m.fase(), 2);
  m.ponerPantalla(3); tap(233, 233); assert.equal(m.recordar(), 30); m.ponerPantalla(CARA); go(5 * 60000);
  go(29 * 60000, (k) => [233 + 80 * Math.sin(k * 9000), 330]); assert.equal(m.avisando(), 0);  // no sale mientras lo acarician
  go(9000); assert.equal(m.avisando(), 1); tap(233, 233); assert.equal(m.avisando(), 0);
  console.log("ok   tocar cambia los ajustes y calla el aviso; detener pide dejar el dedo");
}
{
  const { m, tap, swipe, heard } = await make();
  m.ponerPantalla(SONIDO); assert.equal(m.volumen(), 2);
  tap(233, 233); assert.equal(m.volumen(), 3); tap(233, 233); assert.equal(m.volumen(), 0);
  heard.clear(); m.sonido(); swipe(-160); tap(154, 223); assert.deepEqual([...heard], [0]);
  const n = await make(23); n.heard.clear(); n.swipe(-160); assert.deepEqual([...n.heard], [0]);
  console.log("ok   volumen, sin sonido y silencio de noche");
}
{
  const { m, go, tap, swipe } = await make();
  let t = 60000; for (let i = 0; i < 100; i++) m.mover(0, -1, 0, t += 16);
  assert.equal(m.volteado(), 1);
  m.ponerPantalla(1); swipe(-160); assert.equal(m.pantalla(), 0);  // de cabeza, el sentido se invierte
  console.log("ok   de cabeza el dedo tambien se voltea");
}
{
  const { m, tap, hold, go, heard } = await make();
  const put = (s) => { const b = new Uint8Array(m.memory.buffer, m.texto(), 256); b.fill(0); b.set(new TextEncoder().encode(s)); };
  put("http://192.168.1.50/#abcdefghjkmn"); m.enlace(); m.ponerPantalla(CELULAR); go(100);
  tap(233, 233); assert.equal(m.otraClave(), 0); hold(); assert.equal(m.otraClave(), 1);
  put("Ya voy"); m.mensaje(); m.ponerPantalla(CARA); go(200); assert.equal(m.avisando(), 1); assert.ok(heard.has(11));
  tap(233, 233); assert.equal(m.avisando(), 0); assert.equal(m.pantalla(), CARA);
  console.log("ok   celular: un roce no cambia la clave; el mensaje suena y se quita tocando");
}
{
  const { m } = await make();
  for (let s = 1; s < 12; s++) {
    assert.ok(m.decir(s));
    let peak = 0, blocks = 0, jump = 0, before = 0;
    while (m.hablando()) {
      for (const v of new Int16Array(m.memory.buffer, m.oir(), 1600)) {
        peak = Math.max(peak, Math.abs(v)), jump = Math.max(jump, Math.abs(v - before)), before = v;
      }
      assert.ok(++blocks < 40, `el sonido ${s} no termina`);
    }
    assert.ok(peak > 4000 && peak < 32000, `volumen del sonido ${s}: ${peak}`);
    assert.ok(jump < 18000 && Math.abs(before) < 200, `chasquido en el sonido ${s}`);
  }
  console.log("ok   los 11 sonidos se oyen, terminan y no truenan");
}
{
  const [a, b] = [await make(), await make()].map((x) => x.m);
  for (let i = 0, ms = 5000; i < 900; i++, ms += 16) {
    for (const x of [a, b]) {
      if (i % 90 === 0) x.disfraz((i / 90) % 7), x.pila(i % 180 ? 3560 : 4000);
      if (i % 200 === 150) x.ponerEmocion(((i / 200) | 0) % 5);
      x.tocar(i % 100 < 6 ? 1 : 0, 154, 223, ms);
    }
    b.ponerPantalla(0);
    const pa = a.cuadro(ms), pb = b.cuadro(ms), n = 466 * 466 * 4;
    if (i % 5 === 0) assert.ok(Buffer.from(a.memory.buffer, pa, n).equals(Buffer.from(b.memory.buffer, pb, n)), `rastro en el cuadro ${i}`);
  }
  console.log("ok   900 cuadros redondos sin rastros");
}
