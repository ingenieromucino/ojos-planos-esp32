// Nombre del monito que la pagina escribe al instalar (web/nombre.js).
#pragma once

namespace nombre {
bool guardar(const char* name);  // el que se elige desde el celular; "" = sin nombre
bool leer(char* out);  // out de monito::NAME_BYTES; false = no le pusieron
}
