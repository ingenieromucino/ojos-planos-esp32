#pragma once
#include <monito.h>
namespace audio {
bool begin();  // despues de Wire.begin()
void play(monito::Sound s, int volume);
}  // namespace audio
