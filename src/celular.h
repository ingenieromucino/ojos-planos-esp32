// Control desde el celular: una pagina que sirve la propia placa en la red de casa.
// Solo obedece a quien trae la clave del codigo QR.
#pragma once
#include <monito.h>

namespace celular {
void step(monito::App& app, uint32_t ms);  // llamar en cada vuelta de loop()
}
