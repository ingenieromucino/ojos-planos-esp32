// El nombre del monito. La pagina lo escribe por USB en su propio sector de la memoria de la
// placa (particion "nombre" de partitions.csv); no se manda a internet.
// Formato, que lee leerNombre() en lib/monito: "MONITO1:", largo, suma, texto UTF-8.
export const LUGAR = 0x316000;
export const MAXIMO = 12;

// Solo letras que la pantalla sabe dibujar
export const limpiar = (t) => t.normalize("NFC").replace(/Ü/g, "U").replace(/[^A-Za-z0-9áéíóúñüÁÉÍÓÚÑ .'-]/g, "")
  .replace(/\s+/g, " ").trimStart().slice(0, MAXIMO);

export function sector(nombre) {
  const texto = new TextEncoder().encode(limpiar(nombre).trim());
  const datos = new Uint8Array(4096).fill(0xff);
  datos.set(new TextEncoder().encode("MONITO1:"));
  datos[8] = texto.length;
  datos[9] = texto.reduce((a, b) => (a + b) & 255, 0x5a);
  datos.set(texto, 10);
  return datos;
}
