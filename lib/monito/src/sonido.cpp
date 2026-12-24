#include "sonido.h"

#include "lienzo.h"

namespace monito {

// Cada lista termina con una nota de 0 ms
const Voz::Note Voz::HOLA[] = {{520, 780, 130, 70, 0}, {0, 0, 40, 0, 0}, {780, 1050, 190, 80, 3}, {}};
const Voz::Note Voz::CAMBIO[] = {{900, 1150, 45, 40, 0}, {}};
const Voz::Note Voz::FELIZ[] = {{700, 950, 90, 70, 0}, {950, 1250, 90, 75, 0}, {1250, 1500, 150, 80, 3}, {}};
const Voz::Note Voz::SORPRESA[] = {{480, 1400, 170, 80, 0}, {1400, 1300, 110, 60, 2}, {}};
const Voz::Note Voz::ENOJO[] = {{330, 260, 150, 90, 9}, {0, 0, 40, 0, 0}, {300, 200, 260, 95, 10}, {}};
const Voz::Note Voz::BOSTEZO[] = {{420, 640, 350, 50, 2}, {640, 280, 750, 45, 3}, {}};
const Voz::Note Voz::MAREO[] = {{900, 500, 260, 65, 12}, {500, 850, 260, 65, 12}, {850, 420, 380, 60, 14}, {}};
const Voz::Note Voz::PIQUETE[] = {{1300, 700, 90, 85, 0}, {700, 820, 110, 60, 5}, {}};
const Voz::Note Voz::RONRONEO[] = {{300, 340, 420, 55, 14}, {340, 290, 480, 50, 14}, {}};
const Voz::Note Voz::TERMINO[] = {{784, 784, 160, 85, 0}, {0, 0, 40, 0, 0}, {988, 988, 160, 85, 0}, {0, 0, 40, 0, 0},
                                  {1175, 1175, 340, 90, 1}, {0, 0, 350, 0, 0}, {988, 988, 160, 85, 0},
                                  {0, 0, 40, 0, 0}, {1175, 1175, 420, 90, 1}, {}};
const Voz::Note Voz::RECORDATORIO[] = {{880, 880, 150, 70, 0}, {0, 0, 60, 0, 0}, {1100, 1100, 300, 70, 1}, {}};

void Voz::play(Sound s) {
  static const Note* const ALL[] = {nullptr, HOLA, CAMBIO, FELIZ, SORPRESA, ENOJO, BOSTEZO, MAREO, PIQUETE,
                                    RONRONEO, TERMINO, RECORDATORIO};
  static_assert(sizeof(ALL) / sizeof(ALL[0]) == int(Sound::COUNT), "falta un sonido");
  if (s >= Sound::COUNT || !ALL[int(s)]) return;
  note_ = ALL[int(s)];
  at_ = 0;
}

void Voz::render(int16_t* out, int n) {
  for (int i = 0; i < n; i++) {
    if (!note_) {
      out[i] = 0;
      continue;
    }
    const int length = note_->ms * (SAMPLE_RATE / 1000);
    const float t = float(at_) / length;
    const float wobble = 1 + note_->wobble * 0.01f * sine(float(at_) * 22 / SAMPLE_RATE);
    phase_ += mix(note_->from, note_->to, t) * wobble / SAMPLE_RATE;
    if (phase_ >= 1) phase_ -= 1;
    // Entra en 6 ms y sale en 25 para que no truene
    const float edge = minv(minv(at_ / 96.0f, (length - at_) / 400.0f), 1.0f);
    const float wave = 0.72f * sine(phase_) + 0.2f * sine(phase_ * 2) + 0.08f * sine(phase_ * 3);
    out[i] = int16_t(wave * edge * note_->loud * 280);
    if (++at_ >= length) {
      at_ = 0;
      if (!(++note_)->ms) note_ = nullptr;
    }
  }
}

}  // namespace monito
