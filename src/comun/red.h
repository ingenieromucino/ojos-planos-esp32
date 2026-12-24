// WiFi, Improv Serial, hora y clima. Todo corre en tareas aparte para que
// la animacion nunca se detenga esperando a la red.
#pragma once
#include <monito.h>

namespace red {
void begin();
monito::Clock clock();
monito::Weather weather();
monito::Wifi wifi();
}  // namespace red
