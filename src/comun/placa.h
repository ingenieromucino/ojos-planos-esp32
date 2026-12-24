// Lo que cada placa sabe hacer. Lo cumple src/placa_*/placa.cpp; el resto del programa
// no sabe en cual esta corriendo.
#pragma once
#include <monito.h>

namespace placa {
void light(int level);  // 0 a 255; es lo primero que se llama
void begin();           // pantalla con franjas de prueba, sensores y lo demas
void fail(const char* message);
// Manda a la pantalla solo la zona que cambio, girada 180 grados si esta de cabeza
void show(const uint16_t* image, const monito::Rect& r, bool flipped);
int millivolts();  // pila; 0 = no hay
// Gravedad vista desde la pantalla: x derecha, y abajo, z hacia quien la mira
bool gravity(float& x, float& y, float& z);
// Dedo en pixeles de la pantalla; regresa false si la placa no es tactil
bool finger(bool& down, int& x, int& y);
void sound(monito::Sound s, int volume);  // volumen de 1 a 3
}  // namespace placa
