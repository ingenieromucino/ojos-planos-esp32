// El monito completo (cara, tablero, boton y modo noche) sin nada del hardware.
// La placa y el simulador de la pagina usan exactamente este codigo.
#pragma once
#include "lienzo.h"

namespace monito {

enum Emotion : uint8_t { NORMAL, FELIZ, SORPRENDIDO, ENOJADO, SUENO, EMOTION_COUNT };
enum Screen : uint8_t { CARA, TABLERO };
enum class Wifi : uint8_t { SIN_CONFIGURAR, CONECTANDO, CONECTADO, SIN_SENAL };

struct Clock {
  bool valid = false;
  int hour = 0, minute = 0, weekday = 0, day = 1, month = 1;  // weekday: 0 = domingo
};
struct Weather {
  bool valid = false;
  int temp = 0, max = 0, min = 0, rain = 0, code = 0;  // code: codigo WMO
  bool day = true;
};

// Todo lo que define una expresion. Los valores viajan con resortes entre emociones.
struct Pose {
  float eyeW, eyeH;           // radios del ojo
  float lid;                  // parpado de arriba: 0 abierto, 1 cerrado
  float lidTilt;              // positivo: baja hacia la nariz (enojo)
  float cheek;                // parpado de abajo: 0 nada, 1 hasta la mitad
  float pupil;                // radio
  float browY, browTilt, browCurve;
  float mouthW, mouthCurve, mouthOpen;
  float blush;
};
constexpr int POSE_FIELDS = sizeof(Pose) / sizeof(float);

class App {
 public:
  Lienzo canvas;

  void begin(uint16_t* framebuffer, uint32_t seed);
  void setClock(const Clock& c) { clock_ = c; }
  void setWeather(const Weather& w) { weather_ = w; }
  void setWifi(Wifi w) { wifi_ = w; }
  void button(bool pressed, uint32_t ms);  // llamar seguido con el estado de BOOT
  // Avanza la animacion, dibuja y devuelve la zona de pantalla que cambio.
  Rect frame(uint32_t ms);

  bool night() const { return clock_.valid && (clock_.hour >= 23 || clock_.hour < 7); }
  uint8_t brightness() const { return night() ? 20 : 255; }
  Screen screen() const { return screen_; }
  Emotion emotion() const { return sleeping_ ? SUENO : emotion_; }
  void setScreen(Screen s) { screen_ = s; redraw_ = true; }
  void setEmotion(Emotion e);
  void rest() { awake_ = false; }  // termina los 30 s despierto de noche

 private:
  float random(float lo, float hi);
  void stepFace(float dt);
  Rect drawFace();
  void drawEye(int side, float cx, float cy);
  Rect drawBoard();
  void drawWeatherIcon(int cx, int cy, Color paper);

  Clock clock_;
  Weather weather_;
  Wifi wifi_ = Wifi::SIN_CONFIGURAR;
  Screen screen_ = CARA;
  Emotion emotion_ = NORMAL;
  bool sleeping_ = false, redraw_ = true;
  uint32_t rng_ = 1, now_ = 0, lastFrame_ = 0;
  uint32_t awakeUntil_ = 0;
  bool awake_ = false;

  bool raw_ = false, pressed_ = false, longDone_ = false;
  uint32_t rawSince_ = 0, pressedAt_ = 0;

  Pose pose_{}, speed_{};
  Color skin_{};
  uint16_t drawnSkin_ = 0;
  Rect previous_;
  float lookX_ = 0, lookY_ = 0, goalX_ = 0, goalY_ = 0, lookWait_ = 1;
  float blinkWait_ = 2, blinkT_ = -1, blink_ = 0;
  float breath_ = 0;

  char boardKey_[96] = {};
};

const char* weatherText(int code);

}  // namespace monito
