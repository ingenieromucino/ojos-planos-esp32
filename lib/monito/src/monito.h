// El monito completo (cara, tablero, boton y modo noche) sin nada del hardware.
// La placa y el simulador de la pagina usan exactamente este codigo.
#pragma once
#include "lienzo.h"
#include "qr.h"
#include "sonido.h"

namespace monito {

enum Emotion : uint8_t { NORMAL, FELIZ, SORPRENDIDO, ENOJADO, SUENO, EMOTION_COUNT,
                         MAREADO = EMOTION_COUNT };  // MAREADO solo sale al sacudirlo, no con el boton
enum Screen : uint8_t { CARA, TABLERO, POMODORO, RECORDATORIOS, OJOS, DISFRAZ, CUMPLE, CUENTA, PILA, CELULAR, SONIDO, SCREEN_COUNT,
                        MENSAJE = SCREEN_COUNT };  // MENSAJE solo sale como aviso
// La placa sin bocina no tiene la pantalla de sonido, que por eso va al final
constexpr int SCREENS = ROUND ? SCREEN_COUNT : SONIDO;
enum class Costume : uint8_t { NINGUNO, NAVIDAD, ANO_NUEVO, AMOR, PATRIAS, MUERTOS, CUMPLE, COUNT };
constexpr int EYE_COLORS = 7;
enum class Phase : uint8_t { LISTO, TRABAJO, DESCANSO };
enum class Wifi : uint8_t { SIN_CONFIGURAR, CONECTANDO, CONECTADO, SIN_SENAL };

struct Clock {
  bool valid = false;
  int hour = 0, minute = 0, weekday = 0, day = 1, month = 1;  // weekday: 0 = domingo
  int year = 2026;
};
struct Date {
  uint8_t month = 0, day = 0;  // month 0 = sin fecha
};
// Lo que la persona elige con BOOT; la placa lo guarda en su memoria
struct Settings {
  uint8_t reminders = 0;  // minutos; 0 = apagados
  uint8_t eyes = 0;
  uint8_t costume = 0;  // 0 = segun la fecha; si no, 1 + Costume
  Date birthday, event;
  uint8_t volume = 2;  // 0 = sin sonido, hasta 3
};
struct Weather {
  bool valid = false;
  int temp = 0, max = 0, min = 0, rain = 0, code = 0;  // code: codigo WMO
  bool day = true;
  bool hasTomorrow = false;
  int tomorrowMax = 0, tomorrowMin = 0, tomorrowRain = 0, tomorrowCode = 0;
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

// Nombre escrito por la pagina: "MONITO1:", largo, suma y texto UTF-8 (hasta 12 letras)
constexpr int NAME_BYTES = 25, NAME_SECTOR = 10 + NAME_BYTES - 1;
bool readName(const uint8_t* sector, char* out);
void writeName(const char* name, uint8_t* sector);  // NAME_SECTOR bytes
// Deja solo lo que la pantalla sabe dibujar, sin espacios de mas. out: 2 * letters + 1 bytes
int cleanText(const char* in, char* out, int letters);
constexpr int NAME_LETTERS = 12, MESSAGE_LETTERS = 60;

class App {
 public:
  Lienzo canvas;

  void begin(uint16_t* framebuffer, uint32_t seed);
  void setClock(const Clock& c) { clock_ = c; }
  void setWeather(const Weather& w) { weather_ = w; }
  void setWifi(Wifi w) { wifi_ = w; }
  // Voltaje de la pila en milivolts; menos de 2.8 V = no hay pila. Llamar cada 2 s.
  void setBattery(int millivolts);
  int battery() const { return percent_; }  // 0 a 100; -1 = sin pila
  bool batteryLow() const { return low_; }
  // Se presenta al encender; si es recien instalado, primero abre los ojos como al nacer
  void setName(const char* name, bool newborn);
  const char* name() const { return name_; }
  // Control por celular: direccion del codigo QR ("" = sin WiFi) y lo que se puede ordenar
  void setLink(const char* url);
  const char* link() const { return link_; }
  const char* lastMessage() const { return message_; }
  bool takeRekey() { const bool r = rekey_; rekey_ = false; return r; }  // pidieron otra clave
  void message(const char* text);
  void focus(bool start);
  int focusLeft() const { return phase_ == Phase::LISTO ? 0 : int(phaseEnd_ - now_) / 1000; }
  void show(Emotion e) { setEmotion(e); if (!configuring()) setScreen(CARA); }
  bool greeting() const { return greetUntil_ && int32_t(greetUntil_ - now_) > 0; }
  void button(bool pressed, uint32_t ms);  // llamar seguido con el estado de BOOT
  // Dedo en la pantalla, en pixeles; opcional. Llamar seguido, tambien cuando ya no hay dedo.
  // Deslizar cambia de pantalla; en la cara: acariciar, tocar un ojo o dejar el dedo quieto.
  void touch(bool down, int px, int py, uint32_t ms);
  // Lo que hay que sonar desde la ultima vez que se pregunto
  Sound takeSound() { const Sound s = sound_; sound_ = Sound::NADA; return s; }
  // Hacia donde jala la gravedad vista desde la pantalla, en g: x derecha, y abajo,
  // z hacia quien la mira. De pie: (0,1,0); acostada boca arriba: (0,0,-1).
  // Es opcional: sin sensor nunca se llama y todo lo demas funciona igual.
  void motion(float x, float y, float z, uint32_t ms);
  // Avanza la animacion, dibuja y devuelve la zona de pantalla que cambio.
  Rect frame(uint32_t ms);

  // La placa esta de cabeza: quien muestre la imagen debe girarla 180 grados
  bool flipped() const { return flipped_; }
  bool night() const { return clock_.valid && (clock_.hour >= 23 || clock_.hour < 7); }
  uint8_t brightness() const {
    // Un mensaje del celular no ilumina el cuarto de noche
    if ((!alerting_ || alertScreen_ == MENSAJE) && (night() || faceDown_)) return 20;
    return low_ ? 110 : 255;  // con poca pila baja la luz para que dure mas
  }
  Screen screen() const { return screen_; }
  Emotion emotion() const { return reacting_ ? reaction_ : screen_ == OJOS || screen_ == DISFRAZ ? NORMAL : sleeping_ || faceDown_ ? SUENO : emotion_; }
  void setScreen(Screen s) { screen_ = s, redraw_ = true, edit_ = 0, touchedAt_ = now_; }
  void setEmotion(Emotion e);
  // Cada cuantos minutos recuerda tomar agua, estirarse y descansar la vista; 0 = apagado
  int reminders() const { return set_.reminders; }
  void setReminders(int minutes) { set_.reminders = minutes, remindAt_ = now_ + minutes * 60000u, due_ = false; }
  const Settings& settings() const { return set_; }
  void setSettings(const Settings& s);
  int eyeColor() const { return set_.eyes; }
  Costume costume() const;                         // segun la fecha
  int daysTo(Date d) const;  // dias que faltan; 0 = hoy
  bool alerting() const { return alerting_; }
  Phase phase() const { return phase_; }
  float lookX() const { return lookX_; }
  void rest() { awake_ = false; }  // termina los 30 s despierto de noche

 private:
  float random(float lo, float hi);
  void react(Emotion e, uint32_t ms) {
    if (!reacting_ || reaction_ != e) play(soundOf(e));
    reacting_ = true, reaction_ = e, reactUntil_ = now_ + ms;
  }
  static Sound soundOf(Emotion e);
  void play(Sound s);
  void step(int dir);  // siguiente o anterior: pantalla, mes o dia
  void tap(float x, float y);
  Rect drawSound();
  void stepFace(float dt);
  Rect drawFace();
  void drawEye(int side, float cx, float cy);
  void drawHat();
  Rect drawBoard();
  void drawWeatherIcon(int cx, int cy, Color paper, int code, bool day);
  void startPhase(Phase p, uint32_t minutes);
  void stepPomodoro();
  Rect drawPomodoro();
  void alert(Screen s, uint32_t ms);
  void stepReminders();
  void drawReminderIcon(int kind, float cx, float cy, Color ink);
  Rect drawReminders();
  void shortPress() { step(1); }
  void longPress();
  // Eligiendo algo: aqui no se interrumpe con avisos
  bool configuring() const { return edit_ || (screen_ >= RECORDATORIOS && screen_ <= CUMPLE) || screen_ == SONIDO; }
  Date& slot() { return screen_ == CUMPLE ? set_.birthday : set_.event; }
  Rect drawDate();
  Rect drawBattery();
  Rect drawPhone();
  Rect drawMessage();
  void drawCostumeBack();
  void drawCake();
  void heart(float cx, float cy, float r, Color c, float alpha = 1);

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

  Sound sound_ = Sound::NADA;
  bool finger_ = false, held_ = false, petting_ = false;
  float fromX_ = 0, fromY_ = 0, fingerX_ = 0, fingerY_ = 0, path_ = 0;
  uint32_t fingerAt_ = 0, purrAt_ = 0;
  int pokedSide_ = 0, pokes_ = 0;  // ojo picado: -1 izquierdo, 1 derecho
  uint32_t pokedAt_ = 0;
  int soundKey_ = -1;

  Pose pose_{}, speed_{};
  Color skin_{};
  uint16_t drawnSkin_ = 0;
  Rect previous_;
  float lookX_ = 0, lookY_ = 0, goalX_ = 0, goalY_ = 0, lookWait_ = 1;
  float blinkWait_ = 2, blinkT_ = -1, blink_ = 0;
  float breath_ = 0;

  // Movimiento: gravedad filtrada, postura de reposo (se aprende sola) y sacudida
  struct Vec { float x, y, z; };
  Vec gravity_{}, resting_{};
  bool moved_ = false, leaning_ = false, faceDown_ = false;
  bool flipped_ = false;
  float upside_ = 0;
  float shake_ = 0, still_ = 0, turned_ = 0, leanX_ = 0, leanY_ = 0;
  uint32_t motionAt_ = 0;
  bool reacting_ = false;
  Emotion reaction_ = NORMAL;
  uint32_t reactUntil_ = 0;
  float spin_ = 0;

  // Pomodoro: 25 min de trabajo y 5 de descanso; cada cuarto descanso es de 15
  Phase phase_ = Phase::LISTO;
  uint32_t phaseEnd_ = 0, phaseLength_ = 1, alertUntil_ = 0;
  int done_ = 0;
  bool alerting_ = false, ring_ = false;  // ring_: aviso del pomodoro por salir
  bool due_ = false;                      // recordatorio por salir
  Screen shown_ = CARA;
  int pomodoroKey_ = -1;
  Screen alertScreen_ = POMODORO;
  Settings set_;
  int edit_ = 0;  // eligiendo fecha: 0 no, 1 mes, 2 dia
  Date draft_;
  uint32_t touchedAt_ = 0;
  int dateKey_ = -1;
  int kind_ = 2, remindersKey_ = -1;
  uint32_t remindAt_ = 0;

  char link_[QR_BYTES + 1] = {}, message_[MESSAGE_LETTERS * 2 + 1] = {};
  bool rekey_ = false, mail_ = false;  // mail_: mensaje por salir
  int messageKey_ = -1;

  enum class Greet : uint8_t { NADA, HOLA, NACE, NOMBRE };
  void greet(Greet g, uint32_t ms) { greet_ = g, greetUntil_ = (now_ + ms) | 1; }
  char name_[NAME_BYTES] = {};
  Greet greet_ = Greet::NADA, pending_ = Greet::NADA;
  uint32_t greetUntil_ = 0;
  bool born_ = false;  // esta en la animacion de nacer
  float lift_ = 0;     // la cara sube un poco para dejar lugar al letrero

  float millivolts_ = 0;
  int percent_ = -1, batteryKey_ = -1;
  bool low_ = false;

  char boardKey_[96] = {};
};

const char* weatherText(int code);

}  // namespace monito
