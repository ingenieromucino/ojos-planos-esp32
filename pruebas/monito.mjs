// Prueba la logica y el dibujo usando el mismo WebAssembly del simulador.
import { createHash } from "node:crypto";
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
assert.equal(e.pantalla(), 2);
run(150, 1); run(100);
assert.equal(e.pantalla(), 3);
run(150, 1); run(100);
for (const want of [4, 5, 6, 7, 8, 9]) { assert.equal(e.pantalla(), want); run(150, 1); run(100); }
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

// Movimiento
{
  const m = await make();
  m.iniciar(3), m.wifi(2), m.reloj(1, 12, 0, 3, 23, 12);
  let t = 1000;
  const move = (ms, f) => { for (const from = t, end = t + ms; t < end; t += 30) { m.mover(...f((t - from) / 1000), t); m.cuadro(t); } };
  const quiet = () => [0, 1, 0], shake = (s) => [Math.sin(s * 28) * 2, 1, 0];
  move(3000, quiet); assert.equal(m.emocion(), 0);
  move(60, () => [0, 4, 0]); move(500, quiet); assert.equal(m.emocion(), 0);
  move(4000, (s) => [0.12 * Math.sin(s * 30), 1, 0]); assert.equal(m.emocion(), 0);
  console.log("ok   un golpe en la mesa o temblor leve no lo marean");
  move(1200, shake); assert.equal(m.emocion(), 5);
  move(3500, quiet); assert.equal(m.emocion(), 3);
  move(3500, quiet); assert.equal(m.emocion(), 0);
  m.ponerPantalla(1); move(1200, shake); assert.equal(m.emocion(), 5);
  move(7000, quiet); assert.equal(m.pantalla(), 1); assert.equal(m.emocion(), 0);
  m.ponerPantalla(0);
  console.log("ok   al sacudirlo se marea, se enoja y vuelve a como estaba");
  for (const [side, x] of [["izquierda", -0.5], ["derecha", 0.5]]) {
    move(6000, quiet); move(1000, () => [x, 0.86, 0]);
    assert.ok(m.miradaX() * Math.sign(x) > 0.8, `mirada a la ${side}: ${m.miradaX()}`);
  }
  move(6000, () => [0.5, 0.86, 0]);
  let max = 0; for (let i = 0; i < 40; i++) { move(300, () => [0.5, 0.86, 0]); max = Math.max(max, -m.miradaX()); }
  assert.ok(max > 0.2, "no se acostumbro a la nueva postura");
  console.log("ok   mira hacia donde se inclina y se acostumbra a la postura nueva");
  move(3000, () => [0, 0, -1]); assert.equal(m.emocion(), 0); assert.ok(m.brillo() > 50);
  move(2500, () => [0, 0, 1]); assert.equal(m.emocion(), 4); assert.ok(m.brillo() < 50);
  move(600, () => [0, 0, -1]); assert.equal(m.emocion(), 2); assert.ok(m.brillo() > 50);
  move(3000, () => [0, 0, -1]); assert.equal(m.emocion(), 0);
  console.log("ok   boca abajo se duerme y al levantarlo despierta; boca arriba no");
}

// Pomodoro
{
  const m = await make();
  m.iniciar(3), m.wifi(2), m.reloj(1, 12, 0, 3, 23, 12), m.ponerPantalla(2);
  let t = 1000;
  const go = (ms, down = 0, step = 16) => { for (const end = t + ms; t < end; t += step) { m.boton(down, t); m.cuadro(t); } };
  const min = 60000;
  go(100); go(1100, 1); go(100); assert.equal(m.fase(), 1); assert.equal(m.pantalla(), 2);
  go(1100, 1); go(100); assert.equal(m.fase(), 0);
  go(1100, 1); go(100); m.ponerPantalla(1);
  go(24.9 * min, 0, 100); assert.equal(m.fase(), 1);
  go(0.2 * min, 0, 100); assert.equal(m.fase(), 2);
  go(100, 1); go(100); assert.equal(m.pantalla(), 1);  // calla el aviso sin cambiar de pantalla
  go(5 * min, 0, 100); assert.equal(m.fase(), 0);
  go(20000, 0, 100); m.ponerPantalla(2);
  for (let i = 2; i <= 4; i++) {
    go(1100, 1); go(100); assert.equal(m.fase(), 1);
    go(25.3 * min, 0, 100); assert.equal(m.fase(), 2);
    go(5 * min, 0, 100); assert.equal(m.fase(), i === 4 ? 2 : 0);
    go(20000, 0, 100);
  }
  go(10 * min, 0, 100); assert.equal(m.fase(), 0);
  console.log("ok   pomodoro: 25/5, descanso largo al cuarto, se detiene y avisa en cualquier pantalla");
}

// Recordatorios
{
  const m = await make();
  m.iniciar(3), m.wifi(2), m.reloj(1, 12, 0, 3, 23, 12), m.ponerPantalla(3);
  let t = 1000;
  const go = (ms, down = 0, step = 16) => { for (const end = t + ms; t < end; t += step) { m.boton(down, t); m.cuadro(t); } };
  const min = 60000;
  assert.equal(m.recordar(), 0);
  for (const want of [30, 60, 90, 0, 30]) { go(1100, 1); go(100); assert.equal(m.recordar(), want); }
  m.ponerPantalla(0);
  go(29.9 * min, 0, 100); assert.equal(m.avisando(), 0);
  go(0.2 * min, 0, 100); assert.equal(m.avisando(), 1);
  go(90000, 0, 100); assert.equal(m.avisando(), 1);  // no se quita solo enseguida
  go(100, 1); go(100); assert.equal(m.avisando(), 0); assert.equal(m.pantalla(), 0);
  go(30 * min, 0, 100); assert.equal(m.avisando(), 1); go(2.1 * min, 0, 100); assert.equal(m.avisando(), 0);  // maximo 2 minutos
  // En las demas pantallas espera a que regrese el monito
  for (const s of [1, 2, 7]) {
    m.ponerPantalla(s); go(31 * min, 0, 100); assert.equal(m.avisando(), 0); assert.equal(m.pantalla(), s);
    m.ponerPantalla(0); go(4000); assert.equal(m.avisando(), 0); go(1500); assert.equal(m.avisando(), 1); go(100, 1); go(100);
  }
  go(29.5 * min, 0, 100); m.ponerPantalla(6); go(1100, 1); go(100);  // eligiendo cumpleaños: no estorba
  for (let i = 0; i < 6; i++) { go(100, 1); go(10000, 0, 100); assert.equal(m.avisando(), 0); }
  go(40000, 0, 100); assert.equal(m.pantalla(), 0); assert.equal(m.avisando(), 1); go(100, 1); go(100);
  m.reloj(1, 23, 30, 3, 23, 12); go(40 * min, 0, 100); assert.equal(m.avisando(), 0);  // de noche espera
  m.reloj(1, 7, 0, 3, 23, 12); go(200); assert.equal(m.avisando(), 1); go(100, 1); go(100);
  m.ponerPantalla(2); go(100); go(1100, 1); go(100); assert.equal(m.fase(), 1); m.ponerPantalla(0);
  go(24.5 * min, 0, 100); assert.equal(m.avisando(), 0);
  m.ponerPantalla(6); while (m.fase() === 1) { go(1000, 0, 100); m.ponerPantalla(6); }
  go(3000); assert.equal(m.avisando(), 0);  // el aviso del pomodoro tampoco sale mientras se configura
  m.ponerPantalla(0); go(100); assert.equal(m.avisando(), 1); go(1100, 1); go(100); assert.equal(m.avisando(), 0);
  go(20 * min, 0, 100); if (m.avisando()) { go(100, 1); go(100); }
  m.ponerPantalla(3); for (let i = 0; i < 3; i++) { go(1100, 1); go(100); }
  assert.equal(m.recordar(), 0); m.ponerPantalla(0); go(100 * min, 0, 100); assert.equal(m.avisando(), 0);
  console.log("ok   recordatorios: se eligen, avisan a tiempo y solo salen sobre el monito");
}

// Disfraces y color de ojos
{
  const m = await make();
  m.iniciar(3), m.wifi(2);
  assert.equal(m.disfrazHoy(), 0);  // sin fecha no hay disfraz
  const on = (month, day) => (m.reloj(1, 12, 0, 3, day, month), m.disfrazHoy());
  for (const [month, day, want] of [[11, 30, 0], [12, 1, 1], [12, 24, 1], [12, 30, 1], [12, 31, 2], [1, 1, 2], [1, 2, 1],
    [1, 6, 1], [1, 7, 0], [2, 13, 0], [2, 14, 3], [2, 15, 0], [9, 12, 0], [9, 13, 4], [9, 16, 4], [9, 17, 0],
    [10, 30, 0], [10, 31, 5], [11, 1, 5], [11, 2, 5], [11, 3, 0]]) assert.equal(on(month, day), want, `${day}/${month}`);
  let t = 1000;
  const go = (ms, down = 0) => { for (const end = t + ms; t < end; t += 16) { m.boton(down, t); m.cuadro(t); } };
  m.reloj(1, 23, 30, 3, 5, 5), m.ponerPantalla(4), go(100);
  assert.equal(m.emocion(), 0);  // en esa pantalla abre los ojos aunque sea de noche
  for (let i = 1; i <= 7; i++) { go(1100, 1); go(100); assert.equal(m.ojos(), i % 7); assert.equal(m.pantalla(), 4); }
  console.log("ok   disfraces en sus fechas y siete colores de ojos");
}

// Disfraz elegido, cumpleaños y cuenta regresiva, todo con BOOT
{
  const m = await make();
  m.iniciar(3), m.wifi(2), m.anio(2026), m.reloj(1, 12, 0, 4, 24, 12);
  let t = 1000;
  const go = (ms, down = 0) => { for (const end = t + ms; t < end; t += 16) { m.boton(down, t); m.cuadro(t); } };
  const hold = () => { go(1100, 1); go(100); }, tap = () => { go(80, 1); go(80); };
  m.ponerPantalla(5);
  for (const want of [0, 1, 2, 3, 4, 5, 6, -1]) { hold(); assert.equal(m.disfrazElegido(), want); }
  assert.equal(m.disfrazHoy(), 1);
  const pick = (months, days) => { hold(); for (let i = 0; i < months; i++) tap(); hold(); for (let i = 0; i < days; i++) tap(); hold(); };
  m.ponerPantalla(6); pick(2, 28);  // diciembre -> quitar -> enero; dia 1 -> 29
  assert.equal(m.cumple(), 129); assert.equal(m.pantalla(), 6);
  m.reloj(1, 12, 0, 4, 28, 1); assert.equal(m.disfrazHoy(), 0);
  m.reloj(1, 12, 0, 5, 29, 1); assert.equal(m.disfrazHoy(), 6);
  hold(); hold(); hold(); assert.equal(m.cumple(), 129);      // guardar sin cambios
  hold(); tap(); go(31000); assert.equal(m.cumple(), 129);     // abandonar no guarda
  assert.equal(m.pantalla(), 0);                               // y regresa sola
  m.ponerPantalla(6); hold(); for (let i = 0; i < 12; i++) tap(); hold(); assert.equal(m.cumple(), 0);  // quitar
  m.ponerPantalla(7); pick(1, 28); assert.equal(m.cuenta(), 229);
  m.reloj(1, 12, 0, 6, 27, 2); assert.equal(m.faltan(), 1);    // 2026 no es bisiesto: cuenta al 28
  m.anio(2028); m.reloj(1, 12, 0, 1, 28, 2); assert.equal(m.faltan(), 1);
  m.reloj(1, 12, 0, 1, 1, 3); assert.equal(m.faltan(), 364);
  go(40000); assert.equal(m.pantalla(), 7);                    // la cuenta si se queda puesta
  m.ponerPantalla(3); hold(); go(20000); assert.equal(m.avisando(), 0);  // sin aviso hasta que toque
  console.log("ok   disfraz, cumpleaños y cuenta regresiva se eligen con BOOT");
}

// Pila
{
  const m = await make();
  m.iniciar(3), m.reloj(1, 12, 0, 4, 5, 5);
  assert.equal(m.porcentaje(), -1); m.pilaSigue(150); assert.equal(m.porcentaje(), -1); assert.equal(m.brillo(), 255);
  let before = 101;
  for (let mv = 4250; mv >= 3200; mv -= 10) { m.pila(mv); assert.ok(m.porcentaje() <= before && m.porcentaje() >= 0); before = m.porcentaje(); }
  assert.equal(before, 0); m.pila(4200); assert.equal(m.porcentaje(), 100);
  m.pila(3800); for (let i = 0; i < 200; i++) { m.pilaSigue(3800 + (i % 2 ? 40 : -40)); assert.ok(Math.abs(m.porcentaje() - 55) <= 3); }
  m.pila(3560); assert.equal(m.pilaBaja(), 1); assert.equal(m.brillo(), 110);
  m.pilaSigue(3640); assert.equal(m.pilaBaja(), 1);  // un brinco no quita el aviso
  for (let i = 0; i < 60; i++) m.pilaSigue(4000);    // al cargar si
  assert.equal(m.pilaBaja(), 0); assert.equal(m.brillo(), 255);
  m.ponerPantalla(8); for (let t = 1000; t < 32000; t += 16) m.cuadro(t);
  assert.equal(m.pantalla(), 0);  // regresa sola
  m.pila(3560); m.reloj(1, 23, 30, 4, 5, 5); assert.equal(m.brillo(), 20);
  console.log("ok   pila: porcentaje, aviso de pila baja y sin pila");
}

// Nombre: lo escribe la pagina y lo lee el mismo codigo de la placa
{
  const { sector, limpiar } = await import("../web/nombre.js");
  assert.equal(limpiar("  Ñañito <3 😀 Güero largo"), "Ñañito 3 Güe");
  const m = await make();
  m.iniciar(3), m.reloj(1, 12, 0, 4, 5, 5);
  const put = (bytes) => new Uint8Array(m.memory.buffer, m.sectorNombre(), 34).set(bytes.subarray(0, 34));
  let t = 1000;
  const go = (ms, down = 0) => { for (const end = t + ms; t < end; t += 16) { m.boton(down, t); m.cuadro(t); } };
  put(new Uint8Array(4096).fill(255)); assert.equal(m.nombrar(1), 0);  // memoria vacia: sin nombre
  go(100); assert.equal(m.saludando(), 0); assert.equal(m.emocion(), 0);
  put(sector("")); assert.equal(m.nombrar(1), 0);
  const bad = sector("Pancho"); bad[12] ^= 1; put(bad); assert.equal(m.nombrar(1), 0);
  put(sector("ÑÑÑÑÑÑÑÑÑÑÑÑ")); assert.equal(m.nombrar(0), 1);  // el mas largo posible en bytes
  put(sector("Pancho")); assert.equal(m.nombrar(1), 1);
  go(1000); assert.equal(m.emocion(), 4); go(2000); assert.equal(m.emocion(), 2);
  go(1500); assert.equal(m.emocion(), 0); assert.equal(m.saludando(), 1); go(8000); assert.equal(m.saludando(), 0);
  m.nombrar(0); go(100); assert.equal(m.emocion(), 0); assert.equal(m.saludando(), 1); go(5000); assert.equal(m.saludando(), 0);
  m.ponerPantalla(9); go(100, 1); go(100); assert.equal(m.pantalla(), 0); assert.equal(m.saludando(), 1);
  for (let d = 0; d < 50; d++) { t += 86400000; go(100); assert.equal(m.saludando(), 0, `letrero pegado el dia ${d}`); }
  console.log("ok   nombre: nace, saluda y no acepta datos dañados");
}

// De cabeza: la imagen se endereza y todo lo demas sigue igual
{
  const make2 = async (y) => { const m = await make(); m.iniciar(3), m.reloj(1, 12, 0, 4, 5, 5); let t = 1000;
    return [m, (ms, f) => { for (const end = t + ms, from = t; t < end; t += 16) { m.mover(...f((t - from) / 1000), t); m.cuadro(t); } }, y]; };
  const up = () => [0, 1, 0], down = () => [0, -1, 0], flat = () => [0, 0, -1];
  const turn = (a, b) => (s) => { const k = a + (b - a) * Math.min(1, s / 0.6); return [Math.sin(k), Math.cos(k), 0]; };
  const [m, go] = await make2();
  go(2000, up); assert.equal(m.volteado(), 0);
  go(600, turn(0, Math.PI)); go(1500, down); assert.equal(m.volteado(), 1);
  go(3000, down); assert.equal(m.volteado(), 1); assert.equal(m.emocion(), 0);
  go(3000, flat); assert.equal(m.volteado(), 1);  // acostada conserva
  go(3000, down); go(1800, () => [-0.56, -0.83, 0]); assert.ok(m.miradaX() > 0.4);  // la mirada tambien se voltea
  go(4000, down); go(600, turn(Math.PI, 0)); go(1500, up); assert.equal(m.volteado(), 0);
  go(3000, up); go(1500, () => [1, 0, 0]); assert.equal(m.volteado(), 0);  // de lado no
  const [n, go2] = await make2(); go2(100, down); assert.equal(n.volteado(), 1); assert.equal(n.emocion(), 0);  // encendida asi
  go2(3000, down); go2(1500, () => [0, 0, 1]); assert.equal(n.emocion(), 4);  // boca abajo sigue funcionando
  console.log("ok   de cabeza se endereza; acostada o de lado no cambia");
}

// Celular: codigo QR y mensajes
{
  const m = await make(); m.iniciar(3), m.reloj(1, 12, 0, 4, 5, 5);
  let t = 1000, p = 0;
  const go = (ms, down = 0, step = 16) => { for (const end = t + ms; t < end; t += step) { m.boton(down, t); p = m.cuadro(t); } };
  const put = (s) => { const b = new Uint8Array(m.memory.buffer, m.texto(), 256); b.fill(0); b.set(new TextEncoder().encode(s)); };
  const text = (n) => { m.limpiar(n); const b = new Uint8Array(m.memory.buffer, m.texto(), 256); return new TextDecoder().decode(b.subarray(0, b.indexOf(0))); };
  for (const [a, n, b] of [["  hola\n\t mundo ", 60, "hola mundo"], ["🌮 ñ €uro", 60, "ñ uro"], ["áéíóú", 3, "áéí"], ["🌮", 9, ""], ["ab cd", 3, "ab"]]) { put(a); assert.equal(text(n), b); }
  m.ponerPantalla(9); go(1100, 1); go(100); assert.equal(m.otraClave(), 0);  // sin WiFi no hay clave que cambiar
  put("http://192.168.1.50/#abcdefghjkmn"); m.enlace(); go(50);
  // El dibujo se comparo una vez, cuadro por cuadro, con la libreria qrcode de Python y con el lector de OpenCV
  const px = new Uint8Array(m.memory.buffer, p, 320 * 240 * 4); let code = "";
  for (let y = 0; y < 29; y++) for (let x = 0; x < 29; x++) code += px[((36 + y * 6) * 320 + 36 + x * 6) * 4] < 50 ? 1 : 0;
  assert.equal(createHash("sha256").update(code).digest("hex").slice(0, 16), "390e6dea304ec6a8");
  go(1100, 1); go(100); assert.equal(m.otraClave(), 1); assert.equal(m.otraClave(), 0);
  go(100000, 0, 100); assert.equal(m.pantalla(), 9); go(30000, 0, 100); assert.equal(m.pantalla(), 0);
  put("Ya vengo"); m.mensaje(); go(100); assert.equal(m.avisando(), 1); go(280000, 0, 100); assert.equal(m.avisando(), 1); go(30000, 0, 100); assert.equal(m.avisando(), 0);
  m.ponerPantalla(6); go(1100, 1); go(100); put("Espera"); m.mensaje(); go(5000); assert.equal(m.avisando(), 0);  // no estorba al configurar
  m.ponerPantalla(1); go(100); assert.equal(m.avisando(), 1); go(100, 1); go(100); assert.equal(m.avisando(), 0); assert.equal(m.pantalla(), 1);
  put("🌮"); m.mensaje(); go(100); assert.equal(m.avisando(), 0);
  m.reloj(1, 23, 30, 4, 5, 5); put("Noche"); m.mensaje(); go(100); assert.equal(m.avisando(), 1); assert.equal(m.brillo(), 20);
  console.log("ok   celular: codigo QR, y mensajes que caben, esperan y no alumbran de noche");
}

// Dibujar solo lo que cambia debe dar lo mismo que redibujar todo (sin rastros)
const a = await make(), b = await make();
for (const x of [a, b]) x.iniciar(99), x.wifi(2), x.reloj(1, 12, 0, 3, 23, 12);
for (let i = 0, ms = 1; i < 2500; i++, ms += 16) {
  if (i % 400 === 399) for (const x of [a, b]) x.ponerEmocion(((i / 400) | 0) % 5);
  if (i % 250 === 0) for (const x of [a, b]) x.disfraz((i / 250) % 7), x.pila(i % 500 ? 3560 : 4000);
  if (i % 700 === 600) for (const x of [a, b]) {
    new Uint8Array(x.memory.buffer, x.sectorNombre(), 34).set((await import("../web/nombre.js")).sector("Pancho").subarray(0, 34));
    x.nombrar(i > 1000 ? 1 : 0);
  }
  b.ponerPantalla(0);
  if (i > 1500 && i < 1600) for (const x of [a, b]) x.mover(Math.sin(i / 2) * 2, 1, 0, ms);
  const pa = a.cuadro(ms), pb = b.cuadro(ms);
  if (i % 5 === 0) assert.ok(view(a, pa).equals(view(b, pb)), `rastro en el cuadro ${i}`);
}
console.log("ok   2500 cuadros sin rastros ni basura en pantalla");
