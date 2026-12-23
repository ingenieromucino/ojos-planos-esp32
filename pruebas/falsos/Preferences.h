#pragma once
#include "Arduino.h"
// La memoria "NVS" es un archivo, para comprobar que sobrevive a un reinicio.
struct Preferences {
  std::string dir;
  bool begin(const char*, bool) { return dir = getenv("NVS"), true; }
  void end() {}
  String getString(const char* k, const char* d) {
    FILE* f = fopen((dir + "/" + k).c_str(), "r");
    if (!f) return d;
    char b[128];
    size_t n = fread(b, 1, sizeof b, f);
    fclose(f);
    return String(b, n);
  }
  size_t putString(const char* k, const char* v) {
    FILE* f = fopen((dir + "/" + k).c_str(), "w");
    fputs(v, f);
    fclose(f);
    return strlen(v);
  }
};
