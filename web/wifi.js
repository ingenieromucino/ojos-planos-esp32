// Ponerle WiFi a la placa por USB, con el protocolo Improv Serial que ya entiende src/red.cpp.
// La clave va por el cable a la placa; no se manda a internet ni se guarda en la pagina.
const CLAVE = 1, ESTADO = 2, REDES = 4;
const MARCA = [73, 77, 80, 82, 79, 86, 1];  // "IMPROV", version 1
const utf8 = (t) => new TextEncoder().encode(t);

export class Placa {
  constructor(puerto) {
    this.lector = puerto.readable.getReader();
    this.escritor = puerto.writable.getWriter();
    this.bytes = [];
    this.oir = () => {};
    this.fin = this.leer().catch(() => {}).then(() => this.oir("corte"));
  }
  async leer() {
    for (;;) {
      const { value, done } = await this.lector.read();
      if (done) return;
      this.bytes.push(...value);
      this.separar();
    }
  }
  // Entre los paquetes vienen los mensajes normales de la placa: se brincan
  separar() {
    const b = this.bytes;
    while (b.length) {
      const n = Math.min(b.length, MARCA.length);
      if (MARCA.slice(0, n).some((v, i) => v !== b[i])) { b.shift(); continue; }
      if (b.length < 9 || b.length < 10 + b[8]) return;
      const largo = 9 + b[8], suma = b.slice(0, largo).reduce((x, y) => (x + y) & 255, 0);
      if (suma !== b[largo]) { b.shift(); continue; }
      const tipo = b[7], datos = b.slice(9, largo);
      b.splice(0, largo + 1);
      if (tipo === 1) this.oir("estado", datos[0]);
      if (tipo === 2 && datos[0]) this.oir("error", datos[0]);
      if (tipo === 4) {
        const textos = [];
        for (let i = 2; i < 2 + datos[1]; i += datos[i] + 1)
          textos.push(new TextDecoder().decode(new Uint8Array(datos.slice(i + 1, i + 1 + datos[i]))));
        this.oir("respuesta", datos[0], textos);
      }
    }
  }
  mandar(comando, datos = []) {
    const p = [...MARCA, 3, datos.length + 2, comando, datos.length, ...datos];
    p.push(p.reduce((x, y) => (x + y) & 255, 0), 10);
    return this.escritor.write(new Uint8Array(p));
  }
  // Espera hasta que "ver" devuelva algo distinto de undefined
  esperar(ms, ver) {
    return new Promise((bien, mal) => {
      const t = setTimeout(() => { this.oir = () => {}; mal(new Error("tiempo")); }, ms);
      this.oir = (...x) => {
        const r = x[0] === "corte" ? new Error("corte") : ver(...x);
        if (r === undefined) return;
        clearTimeout(t);
        this.oir = () => {};
        r instanceof Error ? mal(r) : bien(r);
      };
    });
  }
  // La placa puede estar reiniciando al abrir el puerto: se le pregunta varias veces
  async saludar(intentos = 12) {
    for (let i = 0; i < intentos; i++) {
      const r = this.esperar(1200, (q, v) => (q === "estado" ? v : undefined));
      r.catch(() => {});
      await this.mandar(ESTADO);
      try { return await r; } catch (e) { if (e.message !== "tiempo") throw e; }
    }
    throw new Error("muda");
  }
  async redes() {
    const lista = [];
    const r = this.esperar(20000, (q, c, t) => {
      if (q !== "respuesta" || c !== REDES) return;
      if (!t.length) return lista;
      lista.push({ nombre: t[0], senal: Number(t[1]), clave: t[2] === "YES" });
    });
    r.catch(() => {});
    await this.mandar(REDES);
    return r;
  }
  async conectar(red, clave) {
    const a = utf8(red), b = utf8(clave);
    const r = this.esperar(25000, (q, v) => (q === "error" ? new Error("rechazo") : q === "respuesta" && v === CLAVE ? true : undefined));
    r.catch(() => {});
    await this.mandar(CLAVE, [a.length, ...a, b.length, ...b]);
    return r;
  }
  async cerrar() {
    await this.lector.cancel().catch(() => {});
    this.lector.releaseLock();
    await this.escritor.close().catch(() => {});
    this.escritor.releaseLock();
  }
}

function iniciar() {
  const $ = (s) => document.querySelector(s);
  const buscar = $("#wifi-buscar"), forma = $("#wifi-forma"), lista = $("#wifi-red"), otra = $("#wifi-otra"), clave = $("#wifi-clave");
  const decir = (t, clase = "") => { $("#wifi-estado").textContent = t; $("#wifi-estado").className = "aviso " + clase; $("#wifi-estado").hidden = false; };
  let puerto = null, placa = null;
  if (!("serial" in navigator) || /Android|iPhone|iPad|Mobile/i.test(navigator.userAgent)) {
    buscar.disabled = true;
    decir("Para esto abre la página en Chrome o Edge, en una computadora.", "error");
    return;
  }
  const soltar = async () => {
    const p = placa, q = puerto;
    placa = puerto = null;
    forma.hidden = true;
    if (p) await p.cerrar();
    if (q) await q.close().catch(() => {});
  };
  const EXPLICA = {
    tiempo: "La placa no contestó. Desconéctala, conéctala otra vez y repite.",
    muda: "La placa no contestó. Revisa que tenga el monito instalado, desconéctala, conéctala y repite.",
    corte: "Se cortó la conexión con la placa. Revisa el cable y repite.",
    rechazo: "No se pudo conectar. Revisa la clave y que la red sea de 2.4 GHz. Tu WiFi anterior sigue guardado.",
  };
  const elegida = () => (lista.value === "otra" ? { nombre: otra.value, clave: true } : lista.selectedOptions[0]?.red);
  const ajustar = () => {
    $("#wifi-otra-campo").hidden = lista.value !== "otra";
    $("#wifi-clave-campo").hidden = !elegida()?.clave;
  };
  lista.addEventListener("change", ajustar);
  $("#wifi-ver").addEventListener("change", (e) => { clave.type = e.target.checked ? "text" : "password"; });

  buscar.addEventListener("click", async () => {
    buscar.disabled = true;
    try {
      if (!placa) {
        const p = await navigator.serial.requestPort();
        await p.open({ baudRate: 115200, bufferSize: 8192 });
        puerto = p;
        placa = new Placa(p);
        decir("Hablando con la placa…");
        await placa.saludar();
      }
      decir("Buscando redes cerca de la placa…");
      const redes = await placa.redes();
      lista.replaceChildren(...redes.map((r, i) => Object.assign(new Option(r.nombre + (r.clave ? "" : " (sin clave)"), String(i)), { red: r })),
        new Option("Otra red (escribir el nombre)", "otra"));
      ajustar();
      forma.hidden = false;
      buscar.textContent = "Buscar otra vez";
      decir(redes.length ? "Elige tu red y escribe la clave." : "No encontré redes de 2.4 GHz. Acerca la placa al módem o prende la zona WiFi del celular, y busca otra vez.");
    } catch (e) {
      const abierto = /open/i.test(e.message);
      decir(e.name === "NotFoundError" ? "No elegiste ningún puerto. La placa suele llamarse “USB JTAG/serial debug unit”."
        : EXPLICA[e.message] ?? (abierto ? "Otra pestaña o programa está usando la placa. Ciérralo y repite." : "No pude hablar con la placa: " + e.message), "error");
      await soltar();
      buscar.textContent = "Elegir mi placa";
    } finally { buscar.disabled = false; }
  });

  forma.addEventListener("submit", async (ev) => {
    ev.preventDefault();
    const red = elegida();
    if (!red?.nombre) return decir("Escribe el nombre de la red.", "error");
    const botones = [buscar, $("#wifi-conectar")];
    botones.forEach((b) => { b.disabled = true; });
    decir(`Conectando a ${red.nombre}…`);
    try {
      await placa.conectar(red.nombre, red.clave ? clave.value : "");
      clave.value = "";
      await soltar();
      buscar.textContent = "Elegir mi placa";
      decir("¡Listo! El monito ya tiene WiFi. En unos segundos sale la hora, y el clima puede tardar un minuto.", "bien");
    } catch (e) {
      decir(EXPLICA[e.message] ?? "Algo falló: " + e.message, "error");
      if (e.message !== "rechazo") { await soltar(); buscar.textContent = "Elegir mi placa"; }
    } finally { botones.forEach((b) => { b.disabled = false; }); }
  });
  // El instalador necesita el puerto libre
  document.querySelector("esp-web-install-button")?.addEventListener("click", soltar, true);
}
if (typeof document !== "undefined") iniciar();
