// Puente entre el codigo del monito y el simulador de la pagina.
#include "monito.h"
using namespace monito;

static uint16_t fb[PW * PH];
static uint32_t rgba[PW * PH];
static App app;
static Weather last;
static int year = 2026;
#define API extern "C" __attribute__((visibility("default")))

API void iniciar(uint32_t seed) { app.begin(fb, seed); }
API void reloj(int valid, int h, int m, int wd, int d, int mo) {
  Clock c;
  c.valid = valid, c.hour = h, c.minute = m, c.weekday = wd, c.day = d, c.month = mo, c.year = year;
  app.setClock(c);
}
API void clima(int valid, int t, int hi, int lo, int rain, int code, int day) {
  Weather w;
  w.valid = valid, w.temp = t, w.max = hi, w.min = lo, w.rain = rain, w.code = code, w.day = day;
  app.setWeather(last = w);
}
API void clima2(int hi, int lo, int rain, int code) {  // manana; llamar despues de clima()
  last.hasTomorrow = true;
  last.tomorrowMax = hi, last.tomorrowMin = lo, last.tomorrowRain = rain, last.tomorrowCode = code;
  app.setWeather(last);
}
API void wifi(int s) { app.setWifi(Wifi(s)); }
API void boton(int down, uint32_t ms) { app.button(down, ms); }
API void mover(float x, float y, float z, uint32_t ms) { app.motion(x, y, z, ms); }
static uint8_t sector[NAME_SECTOR];
API uint8_t* sectorNombre() { return sector; }
API int nombrar(int newborn) {  // lee el sector igual que la placa
  char name[NAME_BYTES] = {};
  const bool ok = readName(sector, name);
  app.setName(name, newborn);
  return ok;
}
API int saludando() { return app.greeting(); }
API void pila(int mv) { app.setBattery(0), app.setBattery(mv); }
API void pilaSigue(int mv) { app.setBattery(mv); }
API int porcentaje() { return app.battery(); }
API int pilaBaja() { return app.batteryLow(); }
API void tocar(int down, int x, int y, uint32_t ms) { app.touch(down, x, y, ms); }
API int ancho() { return PW; }
API int alto() { return PH; }
API int volumen() { return app.settings().volume; }
API int sonido() { return int(app.takeSound()); }
static Voz voz;
static int16_t audio[1600];
API int decir(int s) { voz.play(Sound(s)); return voz.busy(); }
API int16_t* oir() { voz.render(audio, 1600); return audio; }  // 0.1 s a 16 kHz
API int hablando() { return voz.busy(); }
static char text[256];
API char* texto() { return text; }
API void enlace() { app.setLink(text); }
API void mensaje() { app.message(text); }
API int limpiar(int letters) {
  static char out[512];
  const int n = cleanText(text, out, letters);
  for (int i = 0; i <= n && i < 255; i++) text[i] = out[i];
  return n;
}
API int otraClave() { return app.takeRekey(); }
API int volteado() { return app.flipped(); }
API int pantalla() { return app.screen(); }
API int emocion() { return app.emotion(); }
API float miradaX() { return app.lookX(); }
API void anio(int y) { year = y; }  // llamar antes de reloj()
API void disfraz(int c) {  // -1 = segun la fecha
  Settings s = app.settings();
  s.costume = c + 1;
  app.setSettings(s);
}
API int disfrazElegido() { return app.settings().costume - 1; }
API int cumple() { return app.settings().birthday.month * 100 + app.settings().birthday.day; }
API int faltan() { return app.daysTo(app.settings().event); }
API int cuenta() { return app.settings().event.month * 100 + app.settings().event.day; }
API int disfrazHoy() { return int(app.costume()); }
API int ojos() { return app.eyeColor(); }
API int recordar() { return app.reminders(); }
API int avisando() { return app.alerting(); }
API int fase() { return int(app.phase()); }
API int brillo() { return app.brightness(); }
API void ponerEmocion(int e) { app.setEmotion(Emotion(e)); }
API void dormir() { app.rest(); }
API void ponerPantalla(int s) { app.setScreen(Screen(s)); }
// Dibuja y convierte a RGBA solo la zona que cambio, como hace la placa.
API uint32_t* cuadro(uint32_t ms) {
  const Rect r = app.frame(ms);
  for (int y = r.y0; y < r.y1; y++)
    for (int x = r.x0; x < r.x1; x++) {
      const uint32_t p = fb[y * PW + x], R = p >> 11, G = (p >> 5) & 63, B = p & 31;
      rgba[y * PW + x] = 0xFF000000u | (B << 3 | B >> 2) << 16 | (G << 2 | G >> 4) << 8 | (R << 3 | R >> 2);
    }
  return rgba;
}
