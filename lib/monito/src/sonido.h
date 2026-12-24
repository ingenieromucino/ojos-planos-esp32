// Las voces del monito: silbiditos hechos con cuentas, sin archivos de audio.
#pragma once
#include <stdint.h>

namespace monito {

enum class Sound : uint8_t { NADA, HOLA, CAMBIO, FELIZ, SORPRESA, ENOJO, BOSTEZO, MAREO, PIQUETE, RONRONEO,
                             TERMINO, RECORDATORIO, COUNT };
constexpr int SAMPLE_RATE = 16000;

class Voz {
 public:
  void play(Sound s);
  bool busy() const { return note_ != nullptr; }
  // Llena n muestras (un canal); cuando ya no hay nada que decir, ceros
  void render(int16_t* out, int n);

 private:
  struct Note {
    uint16_t from, to, ms;  // Hz al empezar y al terminar; 0 = silencio
    uint8_t loud, wobble;   // 0..100; temblor de la voz en %
  };
  static const Note HOLA[], CAMBIO[], FELIZ[], SORPRESA[], ENOJO[], BOSTEZO[], MAREO[], PIQUETE[], RONRONEO[],
      TERMINO[], RECORDATORIO[];
  const Note* note_ = nullptr;
  int at_ = 0;
  float phase_ = 0;
};

}  // namespace monito
