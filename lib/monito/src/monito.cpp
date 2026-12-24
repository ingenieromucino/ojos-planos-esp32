#include "monito.h"

// Como se dice en pantalla lo que hay que hacer para cambiar algo
#ifdef MONITO_REDONDO
#define CAMBIAR "Toca"
#define DETENER "Mantén el dedo"
#define SEGUIR "Toca"
#else
#define CAMBIAR "Mantén BOOT"
#define DETENER "Mantén BOOT"
#define SEGUIR "Toca BOOT"
#endif

namespace monito {

static constexpr Color INK = hex(0x231B33), CREAM = hex(0xFFF7E6), PINK = hex(0xF2607A);

struct Look {
  Pose pose;
  Color skin;
};
static const Look LOOKS[EMOTION_COUNT + 1] = {
    //  ojo      lid   tilt  chk   pup  cejas y/incl/curva  boca w/curva/abre  rubor
    {{47, 53, 0.00f, 0.00f, 0.00f, 25, -70, 0.00f, 7, 24, 7, 0, 0.35f}, hex(0x35B5A4)},
    {{50, 52, 0.02f, 0.00f, 0.62f, 27, -76, -0.08f, 11, 34, 6, 24, 1.00f}, hex(0xFFC043)},
    {{53, 62, -0.10f, 0.00f, 0.00f, 16, -84, -0.10f, 13, 12, -9, 21, 0.20f}, hex(0xA993EC)},
    {{49, 48, 0.24f, 0.44f, 0.12f, 22, -51, 0.46f, 0, 27, -10, 0, 0.00f}, hex(0xEC5B4B)},
    {{47, 47, 0.64f, -0.06f, 0.00f, 24, -58, -0.14f, 4, 11, 3, 5, 0.45f}, hex(0x3A4A82)},
    {{51, 53, 0.04f, -0.05f, 0.00f, 20, -76, -0.30f, 5, 23, 0, 0, 0.25f}, hex(0x9CC56B)},
};
static const struct {
  const char* name;
  Color color;
} EYES[EYE_COLORS] = {{"negros", INK},           {"cafés", hex(0x8A4B24)}, {"color miel", hex(0xC98A1B)},
                      {"verdes", hex(0x2E9E5B)}, {"azules", hex(0x2F7FD6)}, {"morados", hex(0x8A4FD0)},
                      {"rosas", hex(0xE0508F)}};
static constexpr Color NIGHT_SKIN = hex(0x1C2447);

// ---------- utilidades de texto (sin libc, para WebAssembly) ----------
struct Text {
  char s[96] = {};
  int n = 0;
  Text& add(const char* t) {
    while (*t && n < 95) s[n++] = *t++;
    s[n] = 0;
    return *this;
  }
  Text& add(int v, int digits = 1) {
    char b[12];
    int k = 0;
    if (v < 0) add("-"), v = -v;
    do b[k++] = char('0' + v % 10), v /= 10;
    while (v || k < digits);
    while (k && n < 95) s[n++] = b[--k];
    s[n] = 0;
    return *this;
  }
};

const char* weatherText(int code) {
  if (code == 0) return "Despejado";
  if (code == 1) return "Casi despejado";
  if (code == 2) return "Medio nublado";
  if (code == 3) return "Nublado";
  if (code == 45 || code == 48) return "Niebla";
  if (code >= 51 && code <= 57) return "Llovizna";
  if (code >= 61 && code <= 67) return "Lluvia";
  if ((code >= 71 && code <= 77) || code == 85 || code == 86) return "Nieve";
  if (code >= 80 && code <= 82) return "Chubascos";
  if (code >= 95) return "Tormenta";
  return "Clima variable";
}

// ---------- control ----------
void App::begin(uint16_t* fb, uint32_t seed) {
  canvas.px = fb;
  rng_ = seed ? seed : 1;
  pose_ = LOOKS[NORMAL].pose;
  skin_ = LOOKS[NORMAL].skin;
}

float App::random(float lo, float hi) {
  rng_ ^= rng_ << 13;
  rng_ ^= rng_ >> 17;
  rng_ ^= rng_ << 5;
  return lo + (hi - lo) * float(rng_ >> 8) / 16777216.0f;
}

void App::setEmotion(Emotion e) {
  emotion_ = e;
  reacting_ = false;
  awake_ = true;  // de noche, la emocion elegida se ve 30 s y vuelve el sueno
  awakeUntil_ = now_ + 30000;
  play(soundOf(e));
}

void App::button(bool down, uint32_t ms) {
  now_ = ms;
  if (down != raw_) raw_ = down, rawSince_ = ms;
  if (ms - rawSince_ < 25) return;  // rebotes
  if (raw_ && !pressed_) {
    pressed_ = true;
    longDone_ = false;
    pressedAt_ = rawSince_;
  } else if (!raw_ && pressed_) {
    pressed_ = false;
    if (!longDone_) shortPress();
  }
  if (pressed_ && !longDone_ && ms - pressedAt_ >= 1000) {
    longDone_ = true;
    longPress();
  }
}

static int monthDays(int month) {
  return month == 2 ? 29 : month == 4 || month == 6 || month == 9 || month == 11 ? 30 : 31;
}

void App::setSettings(const Settings& s) {
  const int before = set_.reminders;
  set_ = s;
  if (s.eyes >= EYE_COLORS) set_.eyes = 0;
  if (s.costume > int(Costume::COUNT)) set_.costume = 0;
  auto check = [](Date& d) {
    if (d.month < 1 || d.month > 12 || d.day < 1 || d.day > monthDays(d.month)) d = Date();
  };
  check(set_.birthday), check(set_.event);
  if (s.volume > 3) set_.volume = 2;
  if (s.reminders != before) setReminders(s.reminders);
  redraw_ = true;
}

void App::step(int dir) {
  touchedAt_ = now_;
  redraw_ = true;
  if (alerting_) alerting_ = false;  // el primer toque solo calla el aviso
  else if (edit_ == 1) draft_.month = (draft_.month + dir + 13) % 13;  // despues de diciembre: sin fecha
  else if (edit_ == 2) draft_.day = (draft_.day - 1 + dir + monthDays(draft_.month)) % monthDays(draft_.month) + 1;
  else {
    play(Sound::CAMBIO);
    setScreen(Screen((screen_ + dir + SCREENS) % SCREENS));
    if (screen_ == CARA && name_[0]) greet(Greet::NOMBRE, 2500);
  }
}

void App::longPress() {
  touchedAt_ = now_;
  redraw_ = true;
  if (alerting_) {
    alerting_ = false;
    return;
  }
  switch (screen_) {
    case POMODORO:
      focus(phase_ == Phase::LISTO);
      break;
    case CELULAR:
      if (link_[0]) rekey_ = true;
      break;
    case RECORDATORIOS: {
      const int every = set_.reminders;
      setReminders(every == 0 ? 30 : every == 30 ? 60 : every == 60 ? 90 : 0);
      break;
    }
    case OJOS:
      set_.eyes = (set_.eyes + 1) % EYE_COLORS;
      break;
    case DISFRAZ:
      set_.costume = (set_.costume + 1) % (int(Costume::COUNT) + 1);
      break;
    case SONIDO:
      set_.volume = (set_.volume + 1) % 4;
      play(Sound::FELIZ);  // para oir que tan fuerte quedo
      break;
    case CUMPLE:
    case CUENTA:
      if (edit_ == 0) {
        draft_ = slot();
        if (!draft_.month) draft_.month = clock_.valid ? clock_.month : 1, draft_.day = 1;
        edit_ = 1;
      } else if (edit_ == 1 && draft_.month) {
        draft_.day = minv(int(draft_.day), monthDays(draft_.month));
        edit_ = 2;
      } else {
        slot() = draft_.month ? draft_ : Date();
        edit_ = 0;
      }
      break;
    default:
      setEmotion(Emotion((emotion() + 1) % EMOTION_COUNT));
      if (screen_ != CARA) setScreen(CARA);  // para que se vea el cambio
  }
}

// ---------- dedo ----------
void App::touch(bool down, int px, int py, uint32_t ms) {
  now_ = ms;
  if (down) {
    touchedAt_ = ms;
    if (flipped_) px = PW - 1 - px, py = PH - 1 - py;
    const float x = (px - OX) / SCALE, y = (py - OY) / SCALE;
    if (!finger_) {
      finger_ = true, held_ = petting_ = false;
      fromX_ = fingerX_ = x, fromY_ = fingerY_ = y;
      path_ = 0, fingerAt_ = ms;
    }
    const float dx = x - fingerX_, dy = y - fingerY_, moved = root(dx * dx + dy * dy);
    if (moved > 2) path_ += moved, fingerX_ = x, fingerY_ = y;  // menos es temblor
    const float fx = x - fromX_, fy = y - fromY_;
    // Acariciar: el dedo va y viene, asi que recorre mucho mas de lo que se aleja
    if (shown_ == CARA && !alerting_ && !held_ && !petting_ && path_ > 150 && path_ > 1.8f * root(fx * fx + fy * fy)) {
      petting_ = true;
      purrAt_ = ms;
    }
    if (petting_ && moved > 2) react(FELIZ, 1500);
    if (petting_ && int32_t(ms - purrAt_) >= 0) play(Sound::RONRONEO), purrAt_ = ms + 1100;
    if (!held_ && !petting_ && path_ < 18 && ms - fingerAt_ >= 1000) {
      held_ = true;
      longPress();
    }
    return;
  }
  if (!finger_) return;
  finger_ = false;
  if (held_ || petting_) return;
  const float dx = fingerX_ - fromX_, dy = absf(fingerY_ - fromY_);
  if (absf(dx) > 45 && absf(dx) > 1.5f * dy && ms - fingerAt_ < 800) step(dx < 0 ? 1 : -1);
  else if (path_ < 18) tap(fromX_, fromY_);
}

void App::tap(float x, float y) {
  touchedAt_ = now_;
  if (alerting_ || edit_) return step(1);  // calla el aviso, o pasa al mes o dia siguiente
  if (shown_ == CARA) {
    const int side = x < 160 ? -1 : 1;
    const float dx = x - 160 - side * 63, dy = y - 112;
    if (dx * dx + dy * dy > 56 * 56) return react(y > 150 ? FELIZ : SORPRENDIDO, 1300);
    if (now_ - pokedAt_ > 6000) pokes_ = 0;
    pokedSide_ = side, pokedAt_ = now_;
    if (++pokes_ >= 3) pokes_ = 0, react(ENOJADO, 3000);  // a la tercera se enoja
    else play(Sound::PIQUETE);
    return;
  }
  // Detener la concentracion o cambiar la clave del celular pide dejar el dedo: no por un roce
  if (screen_ != TABLERO && screen_ != PILA && screen_ != CELULAR && !(screen_ == POMODORO && phase_ != Phase::LISTO)) longPress();
}

// ---------- sonido ----------
Sound App::soundOf(Emotion e) {
  return e == FELIZ ? Sound::FELIZ : e == SORPRENDIDO ? Sound::SORPRESA : e == ENOJADO ? Sound::ENOJO
         : e == SUENO ? Sound::BOSTEZO : e == MAREADO ? Sound::MAREO : Sound::NADA;
}

void App::play(Sound s) {
  // De noche solo se oye lo que la persona dejo corriendo o esta ajustando
  if (!set_.volume || s == Sound::NADA) return;
  if (night() && s != Sound::TERMINO && screen_ != SONIDO) return;
  sound_ = s;
}

void App::motion(float x, float y, float z, uint32_t ms) {
  now_ = ms;
  if (!moved_) {
    moved_ = true;
    flipped_ = y < -0.6f;  // la encendieron de cabeza
    if (flipped_) x = -x, y = -y;
    gravity_ = resting_ = {x, y, z};
    motionAt_ = ms;
    return;
  }
  if (flipped_) x = -x, y = -y;  // lo demas se mide respecto a la cara, no a la placa
  const float dt = clampv(float(ms - motionAt_) / 1000.0f, 0.0f, 0.1f);
  motionAt_ = ms;
  auto follow = [](Vec& v, float vx, float vy, float vz, float k) {
    v.x += (vx - v.x) * k, v.y += (vy - v.y) * k, v.z += (vz - v.z) * k;
  };
  follow(gravity_, x, y, z, minv(dt / 0.12f, 1.0f));
  const float jx = x - gravity_.x, jy = y - gravity_.y, jz = z - gravity_.z;
  shake_ += (root(jx * jx + jy * jy + jz * jz) - shake_) * minv(dt / 0.35f, 1.0f);

  // De cabeza por mas de medio segundo: la imagen se endereza. Acostada no cambia.
  upside_ = gravity_.y < -0.6f && shake_ < 0.3f ? upside_ + dt : 0;
  if (upside_ > 0.5f) {
    upside_ = 0;
    flipped_ = !flipped_;
    gravity_.x = -gravity_.x, gravity_.y = -gravity_.y;
    resting_ = gravity_;
    redraw_ = true;
    if (!alerting_ && !born_ && !night()) react(SORPRENDIDO, 1200);
    return;
  }

  // Sacudida sostenida: un golpe en la mesa no alcanza
  if (shake_ > 0.45f) react(MAREADO, 2500);

  // Boca abajo se duerme; al levantarlo despierta sorprendido
  if (!faceDown_) {
    turned_ = gravity_.z > 0.8f && shake_ < 0.3f ? turned_ + dt : 0;
    if (turned_ > 0.8f) faceDown_ = true, reacting_ = false;
  } else if (gravity_.z < 0.4f) {
    faceDown_ = false;
    turned_ = 0;
    if (!reacting_) react(SORPRENDIDO, 1800);
  }

  // Inclinado respecto a como suele estar: mira hacia ese lado. Si se queda quieto en
  // la nueva postura, en unos segundos la toma como la normal.
  still_ = shake_ < 0.08f && !faceDown_ ? still_ + dt : 0;
  if (still_ > 2.5f) follow(resting_, gravity_.x, gravity_.y, gravity_.z, minv(dt / 0.8f, 1.0f));
  const float dx = gravity_.x - resting_.x, dy = gravity_.y - resting_.y + gravity_.z - resting_.z;
  const float size = root(dx * dx + dy * dy);
  leaning_ = !faceDown_ && size > (leaning_ ? 0.10f : 0.17f);
  leanX_ = clampv(dx / 0.45f, -1.0f, 1.0f);
  leanY_ = clampv(dy / 0.45f, -1.0f, 1.0f);
}

Rect App::frame(uint32_t ms) {
  const float dt = lastFrame_ ? clampv(float(ms - lastFrame_) / 1000.0f, 0.0f, 0.05f) : 0;
  lastFrame_ = ms;
  now_ = ms;
  if (!greeting()) greetUntil_ = 0;  // si no, reviviria cuando el reloj de 32 bits da la vuelta
  if (awake_ && int32_t(ms - awakeUntil_) >= 0) awake_ = false;
  sleeping_ = night() && !awake_;
  if (reacting_ && int32_t(ms - reactUntil_) >= 0) {
    reacting_ = false;
    if (born_ && reaction_ == SUENO) react(SORPRENDIDO, 1300);
    else if (born_) born_ = false, greet(Greet::NACE, 8000);
    if (reaction_ == MAREADO) react(ENOJADO, 3000);  // se le pasa el mareo y reclama
  }
  if (pending_ != Greet::NADA) {  // el reloj del saludo empieza con el primer cuadro
    if (pending_ == Greet::NACE) born_ = true, react(SUENO, 2500);
    else greet(Greet::HOLA, 5000), play(Sound::HOLA);
    pending_ = Greet::NADA;
  }
  stepFace(dt);
  // Las pantallas de ajustes y la de pila regresan solas al monito
  if (now_ - touchedAt_ > 30000 && !pressed_ && !alerting_) {
    if (edit_) edit_ = 0, redraw_ = true;
    if ((screen_ >= RECORDATORIOS && screen_ <= CUMPLE) || screen_ == PILA || screen_ == SONIDO) setScreen(CARA);
    if (screen_ == CELULAR && now_ - touchedAt_ > 120000) setScreen(CARA);  // tiempo para escanear
  }
  stepPomodoro();
  stepReminders();
  // Un aviso sale en cualquier pantalla. Si reacciona a un movimiento, se
  // asoma la cara y luego regresa lo que estaba.
  const Screen show = alerting_ ? alertScreen_ : reacting_ ? CARA : screen_;
  if (show != shown_) redraw_ = true;
  shown_ = show;
  return show == CARA || show == OJOS || show == DISFRAZ ? drawFace() : show == TABLERO ? drawBoard()
         : show == POMODORO ? drawPomodoro()
         : show == RECORDATORIOS ? drawReminders()
         : show == PILA ? drawBattery() : show == SONIDO ? drawSound()
         : show == CELULAR ? drawPhone() : show == MENSAJE ? drawMessage() : drawDate();
}

// ---------- animacion ----------
// ---------- nombre ----------
bool readName(const uint8_t* in, char* out) {
  const char* magic = "MONITO1:";
  for (int i = 0; i < 8; i++)
    if (in[i] != uint8_t(magic[i])) return false;
  const int n = in[8];
  if (n < 1 || n >= NAME_BYTES) return false;
  uint8_t sum = 0x5A;
  for (int i = 0; i < n; i++) sum += in[10 + i];
  if (sum != in[9]) return false;
  for (int i = 0; i < n; i++) out[i] = char(in[10 + i]);
  out[n] = 0;
  return true;
}

void writeName(const char* name, uint8_t* out) {
  const char* magic = "MONITO1:";
  int n = 0;
  uint8_t sum = 0x5A;
  for (int i = 0; i < NAME_SECTOR; i++) out[i] = 0xFF;
  for (int i = 0; i < 8; i++) out[i] = uint8_t(magic[i]);
  for (; name[n] && n < NAME_BYTES - 1; n++) out[10 + n] = uint8_t(name[n]), sum += out[10 + n];
  out[8] = uint8_t(n);
  out[9] = sum;
}

int cleanText(const char* in, char* out, int letters) {
  int n = 0, count = 0;
  bool space = false;
  while (*in && count < letters) {
    const uint8_t a = uint8_t(*in++);
    int code = a, size = 1;
    if (a >= 0x80) {
      if ((a & 0xE0) != 0xC0 || (uint8_t(*in) & 0xC0) != 0x80) continue;  // emojis y bytes sueltos
      code = (a & 31) << 6 | (uint8_t(*in++) & 63);
      size = 2;
    }
    if (code <= 32) {
      space = n > 0;
      continue;
    }
    bool known = false;
    for (int i = 0; i < kFontTexto.count && !known; i++) known = kFontTexto.glyphs[i].code == code;
    if (!known) continue;
    if (space) {
      if (count + 1 >= letters) break;  // ya no cabe otra palabra
      out[n++] = ' ', count++;
    }
    space = false;
    if (size == 2) out[n++] = char(0xC0 | code >> 6), out[n++] = char(0x80 | (code & 63));
    else out[n++] = char(code);
    count++;
  }
  out[n] = 0;
  return n;
}

void App::setName(const char* name, bool newborn) {
  int n = 0;
  while (name[n] && n < NAME_BYTES - 1) name_[n] = name[n], n++;
  name_[n] = 0;
  pending_ = !n ? Greet::NADA : newborn ? Greet::NACE : Greet::HOLA;
  if (!n) greetUntil_ = 0;
}

// ---------- pila ----------
void App::setBattery(int millivolts) {
  if (millivolts < 2800) {
    percent_ = -1;
    low_ = false;
    millivolts_ = 0;
    return;
  }
  // El voltaje brinca con el WiFi y la luz: se promedia unos 20 s
  const bool first = percent_ < 0;
  millivolts_ = first ? millivolts : millivolts_ + (millivolts - millivolts_) * 0.1f;
  // Descarga tipica de una celda LiPo de 3.7 V; es aproximado
  static constexpr struct { float mv, percent; } CURVE[] = {
      {3300, 0}, {3500, 6}, {3600, 14}, {3700, 32}, {3750, 45}, {3800, 55}, {3900, 71}, {4000, 84}, {4150, 100}};
  constexpr int N = sizeof(CURVE) / sizeof(CURVE[0]);
  float p = millivolts_ <= CURVE[0].mv ? 0 : 100;
  for (int i = 1; i < N; i++)
    if (millivolts_ > CURVE[i - 1].mv && millivolts_ <= CURVE[i].mv)
      p = mix(CURVE[i - 1].percent, CURVE[i].percent, (millivolts_ - CURVE[i - 1].mv) / (CURVE[i].mv - CURVE[i - 1].mv));
  const float change = p - percent_;
  if (first || change > 1.5f || change < -1.5f) percent_ = int(p + 0.5f);  // que el numero no baile
  low_ = percent_ <= (low_ ? 22 : 15);
}

void App::stepFace(float dt) {
  const Emotion e = emotion();
  const Look& goal = LOOKS[e];
  Pose target = goal.pose;
  if (low_ && e == NORMAL && screen_ == CARA) target.lid = 0.4f, target.mouthCurve = -3;  // cansado

  // Resortes: rebotan un poco al cambiar de emocion. Pasos cortos para que sean estables.
  float* x = reinterpret_cast<float*>(&pose_);
  float* v = reinterpret_cast<float*>(&speed_);
  const float* g = reinterpret_cast<const float*>(&target);
  for (int k = 0; k < 4; k++)
    for (int i = 0; i < POSE_FIELDS; i++) {
      v[i] += ((g[i] - x[i]) * 210 - v[i] * 19) * dt / 4;
      x[i] += v[i] * dt / 4;
    }
  const Color skin = sleeping_ ? NIGHT_SKIN : goal.skin;
  skin_ = mix(skin_, skin, minv(dt * 7, 1.0f));

  // Mirada: saltos rapidos y pausas
  lookWait_ -= dt;
  if (lookWait_ < 0) {
    if (e == SUENO) {
      goalX_ = random(-0.4f, 0.4f), goalY_ = random(0.3f, 0.7f), lookWait_ = random(2.5f, 5);
    } else if (e == ENOJADO) {
      goalX_ = random(-0.45f, 0.45f), goalY_ = random(0, 0.3f), lookWait_ = random(1.2f, 3);
    } else if (phase_ == Phase::TRABAJO) {  // concentrado: casi siempre viendo hacia abajo
      goalX_ = random(-0.35f, 0.35f), goalY_ = random(0.35f, 0.75f), lookWait_ = random(1.5f, 4);
    } else if (random(0, 1) < 0.35f) {
      goalX_ = goalY_ = 0, lookWait_ = random(1, 2.6f);
    } else {
      goalX_ = random(-1, 1), goalY_ = random(-0.8f, 0.8f), lookWait_ = random(0.7f, 2.4f);
    }
  }
  if (leaning_ && e != SUENO && e != MAREADO) goalX_ = leanX_, goalY_ = leanY_, lookWait_ = 0.4f;
  if (finger_ && shown_ == CARA && e != SUENO) {  // sigue el dedo
    goalX_ = clampv((fingerX_ - 160) / 110, -1.0f, 1.0f), goalY_ = clampv((fingerY_ - 112) / 90, -1.0f, 1.0f), lookWait_ = 0.4f;
  }
  if (e == MAREADO) goalX_ = sine(spin_) * 0.6f, goalY_ = sine(spin_ + 0.25f) * 0.6f, lookWait_ = 0.4f;
  if ((screen_ == OJOS || screen_ == DISFRAZ) && !reacting_) goalX_ = goalY_ = 0, lookWait_ = 0.4f;
  lift_ += ((greeting() && screen_ == CARA ? 14 : 0) - lift_) * minv(dt * 9, 1.0f);
  spin_ += dt * 0.9f;
  if (spin_ >= 1) spin_ -= 1;
  const float f = minv(dt * (e == SUENO ? 4 : 17), 1.0f);
  lookX_ += (goalX_ - lookX_) * f;
  lookY_ += (goalY_ - lookY_) * f;

  // Parpadeo: cierra rapido, abre mas lento; con sueno todo es mas pesado
  const float slow = e == SUENO ? 4.5f : 1;
  if (blinkT_ < 0) {
    blinkWait_ -= dt;
    if (blinkWait_ < 0) blinkT_ = 0;
  } else {
    blinkT_ += dt / slow;
    if (blinkT_ < 0.07f) blink_ = blinkT_ / 0.07f;
    else if (blinkT_ < 0.11f) blink_ = 1;
    else blink_ = 1 - (blinkT_ - 0.11f) / 0.13f;
    if (blinkT_ > 0.24f) {
      blinkT_ = -1;
      blink_ = 0;
      blinkWait_ = random(0, 1) < 0.18f ? 0.12f : random(1.8f, 5.5f);
    }
  }
  if (e == MAREADO) blink_ = 0, blinkT_ = -1;  // que no tape la espiral
  breath_ += dt / (e == SUENO ? 4.2f : 3.0f);
  if (breath_ >= 1) breath_ -= 1;
}

// ---------- cara ----------
// Corazon de radio 1: tramo vertical en u (-1..1)
static Span heartSpan(float u) {
  const float a = u < 0 ? -u : u, d = a - 0.5f;
  return Span{-0.4f - root(0.25f - d * d), 1 - 1.4f * a};
}
void App::heart(float cx, float cy, float r, Color c, float alpha) {
  canvas.columns(cx - r, cx + r, c, alpha, [&](float x) {
    const Span h = heartSpan((x - cx) / r);
    return Span{cy + h.top * r, cy + h.bottom * r};
  });
}

Costume App::costume() const {
  if (set_.costume) return Costume(set_.costume - 1);
  if (!clock_.valid) return Costume::NINGUNO;
  if (set_.birthday.month && daysTo(set_.birthday) == 0) return Costume::CUMPLE;
  const int day = clock_.month * 100 + clock_.day;
  if (day == 1231 || day == 101) return Costume::ANO_NUEVO;
  if (day >= 1201 || day <= 106) return Costume::NAVIDAD;
  if (day == 214) return Costume::AMOR;
  if (day >= 913 && day <= 916) return Costume::PATRIAS;
  if (day >= 1031 && day <= 1102) return Costume::MUERTOS;
  return Costume::NINGUNO;
}

void App::drawEye(int side, float cx, float cy) {
  const Pose& p = pose_;
  // Un piquete cierra solo ese ojo, y lo abre poco a poco
  const float hurt = pokedSide_ == side && pokedAt_ ? clampv((900 - float(now_ - pokedAt_)) / 250, 0.0f, 1.0f) : 0;
  const float blink = emotion() == MAREADO ? 0 : maxv(blink_, hurt);
  const float rx = p.eyeW + blink * 2, ry = p.eyeH;
  const Color lidColor = mix(skin_, INK, 0.24f);
  auto edge = [&](float x, float r1, float r2) {
    const float u = (x - cx) / r1;
    return r2 * root(1 - u * u);
  };
  const float lid = maxv(p.lid, mix(p.lid, 0.86f, blink));
  // Linea del parpado en cada columna: altura + inclinacion + un poco de curva
  auto lidY = [&](float x) {
    const float u = (x - cx) / rx;
    return cy - ry + 2 * ry * lid - side * u * p.lidTilt * ry * (1 - blink) +
           (lid - 0.5f) * 0.42f * ry * (1 - u * u);
  };
  auto cheekY = [&](float x) {
    const float u = (x - cx) / rx;
    return cy + ry - p.cheek * ry * (1.55f - 0.75f * u * u);
  };

  canvas.ellipse(cx, cy, rx + 3.5f, ry + 3.5f, lidColor);
  canvas.columns(cx - rx, cx + rx, CREAM, 1, [&](float x) {
    const float h = edge(x, rx, ry);
    return Span{maxv(cy - h, lidY(x)), cy + h};
  });
  const float gx = cx + lookX_ * (rx - p.pupil) * 0.62f - side * 3;
  const float gy = cy + lookY_ * (ry - p.pupil) * 0.5f + p.lid * 9;
  auto disc = [&](float dx, float dy, float r, Color c) {
    const float ox = gx + dx, oy = gy + dy;
    canvas.columns(ox - r, ox + r, c, 1, [&](float x) {
      const float h = root(r * r - (x - ox) * (x - ox)), e = edge(x, rx, ry);
      return Span{maxv(maxv(oy - h, cy - e), lidY(x)), minv(oy + h, cy + e)};
    });
  };
  if (emotion() == MAREADO) {  // espiral que gira
    for (float turns = 0, r = 3; r < 37; turns += 3.0f / (6.2832f * r), r = 3 + turns * 13) {
      const float a = turns - spin_;
      disc(sine(a + 0.25f) * r - gx + cx, side * sine(a) * r - gy + cy, 3, INK);
    }
  } else {
    if (costume() == Costume::AMOR && screen_ != OJOS) {  // pupilas de corazon
      const float r = p.pupil * 1.25f;
      canvas.columns(gx - r, gx + r, hex(0xE0304F), 1, [&](float x) {
        const float e = edge(x, rx, ry);
        const Span h = heartSpan((x - gx) / r);
        return Span{maxv(maxv(gy + h.top * r, cy - e), lidY(x)), minv(gy + h.bottom * r, cy + e)};
      });
    } else {
      disc(0, 0, p.pupil, EYES[set_.eyes].color);
      if (set_.eyes) disc(0, 0, p.pupil * 0.62f, INK);
    }
    disc(-p.pupil * 0.34f, -p.pupil * 0.36f, p.pupil * 0.32f, CREAM);
    disc(p.pupil * 0.36f, p.pupil * 0.38f, p.pupil * 0.15f, CREAM);
  }
  // Pestana: filo oscuro del parpado
  canvas.columns(cx - rx - 2, cx + rx + 2, INK, clampv(lid * 8 - 0.5f, 0.0f, 1.0f), [&](float x) {
    const float h = edge(x, rx + 2.5f, ry + 2.5f), y = lidY(x);
    if (y < cy - h || y > cy + h) return Span{0, 0};
    const float t = 2.6f * root(1 - (x - cx) * (x - cx) / ((rx + 2) * (rx + 2))) + 0.6f;
    return Span{y - t, y + t};
  });
  // Cachete: tapa el ojo desde abajo con el color de la piel
  if (p.cheek > 0.01f) {
    const float r = rx + 5;
    canvas.columns(cx - r, cx + r, skin_, 1, [&](float x) {
      return Span{cheekY(x), cy + ry + 6};
    });
  }
}

// Altura del borde de arriba: recto en 0, o la curva de la pantalla redonda
static float rim(float x) {
  if (!ROUND) return 0;
  const float r = PW / 2 / SCALE;
  return 120 - root(r * r - (x - 160) * (x - 160));
}

// Lo que va detras de los ojos
void App::drawCostumeBack() {
  static constexpr Color PARTY[] = {hex(0xF2607A), hex(0xFFC043), hex(0x4FB4F0), hex(0xFFFDF8), hex(0x8A4FD0)};
  switch (costume()) {
    case Costume::NAVIDAD:
      drawHat();
      break;
    case Costume::CUMPLE:
    case Costume::ANO_NUEVO:
      for (int i = 0; i < 26; i++) {  // confeti
        const float y = float((i * 83 + now_ / (22 + i % 4 * 5)) % int(BOTTOM - TOP + 10)) + TOP - 5;
        canvas.ellipse(int(LEFT) + 8 + i * 97 % int(RIGHT - LEFT - 14) + 5 * sine(y / 80 + i * 0.3f), y, 3 + i % 3, 2.5f + i % 2, PARTY[i % 5]);
      }
      for (int i = 0; i < 10; i++) {
        const float x = i * 32;
        canvas.triangle(x + 2, rim(x + 2), x + 30, rim(x + 30), x + 16, rim(x + 16) + 26, PARTY[i % 5]);
      }
      break;
    case Costume::AMOR:
      for (int i = 0; i < 6; i++) {
        const float t = float((now_ + i * 1300) % 7800) / 7800;
        const float fade = t < 0.15f ? t / 0.15f : t > 0.75f ? (1 - t) * 4 : 1;
        heart((i * 53 + 22) % 300 + 10 + 6 * sine(t * 2), BOTTOM - 5 - t * (BOTTOM - TOP - 15), 7 + i % 3 * 2, hex(0xE0304F), fade * 0.8f);
      }
      break;
    case Costume::PATRIAS: {  // ala del sombrero con liston tricolor
      auto brim = [&](float from, float to, Color c) {
        canvas.columns(LEFT, RIGHT, c, 1, [&](float x) {
          const float u = (x - 160) / 160, y = 7 * u * u;
          return Span{maxv(from - y, TOP), to - y};
        });
      };
      if (ROUND) brim(TOP, 2, hex(0xB9822E));  // copa del sombrero
      brim(0, 28, hex(0xD9A441));
      brim(8, 13, hex(0x1E8449)), brim(13, 18, hex(0xFFFDF8)), brim(18, 23, hex(0xC8283C));
      break;
    }
    case Costume::MUERTOS:
      for (int i = 0; i < 12; i++) {  // corona de cempasuchil
        const float x = 6 + i * 28;
        const float y = 6 + rim(x);
        canvas.ellipse(x, y, 15, 15, hex(0xF28C28));
        canvas.ellipse(x, y, 9, 9, hex(0xFFC043));
        canvas.ellipse(x, y, 4, 4, hex(0xF28C28));
      }
      break;
    default:
      break;
  }
}

void App::drawHat() {
  const Color red = hex(0xC8283C), fur = hex(0xFFFDF8);
  const float swing = sine(breath_) * 3 - lookX_ * 5;
  canvas.columns(0, 46, red, 1, [&](float x) {  // punta que cuelga a la izquierda
    const float u = x / 46;
    return Span{0, 58 * (1 - u * u) + 12 + swing * (1 - u)};
  });
  canvas.band(9, red);
  for (int i = 0; i < 15; i++) canvas.ellipse(34 + i * 21, 10 + (i & 1) * 2, 14, 9, fur);
  canvas.ellipse(15, 70 + swing, 13, 13, fur);
}

Rect App::drawFace() {
  const uint16_t skin = rgb565(skin_);
  const bool all = redraw_ || skin != drawnSkin_;
  canvas.touched = Rect();
  if (all) canvas.clear(skin_);
  else if (!previous_.empty()) canvas.fill(previous_, skin_);
  drawnSkin_ = skin;
  redraw_ = false;
  const Rect cleaned = canvas.touched;
  canvas.touched = Rect();

  const Pose& p = pose_;
  // Sobre la piel oscura de la noche, cejas y boca se aclaran para que se noten
  const float light = skin_.r * 0.3f + skin_.g * 0.59f + skin_.b * 0.11f;
  const Color line = mix(INK, CREAM, clampv((66 - light) / 50, 0.0f, 0.55f));
  const float bob = sine(breath_) * 2.2f;
  const float hx = lookX_ * 7, hy = lookY_ * 4 + bob - lift_;  // la cabeza sigue un poco a los ojos
  const float eyeY = 112 + hy;

  const Costume wearing = costume();
  drawCostumeBack();
  for (int side = -1; side <= 1; side += 2) {
    const float cx = 160 + side * 63 + hx;
    canvas.ellipse(160 + side * 116 + hx * 1.2f, 180 + hy, 19, 10.5f, mix(skin_, PINK, 0.75f), p.blush * 0.8f);
    if (wearing == Costume::MUERTOS) {  // petalos alrededor del ojo
      for (int i = 0; i < 16; i++)
        canvas.ellipse(cx + sine(i / 16.0f) * (p.eyeW + 6), eyeY + sine(i / 16.0f + 0.25f) * (p.eyeH + 6), 10, 10,
                       i & 1 ? hex(0xF28C28) : hex(0xE0304F));
    }
    drawEye(side, cx, eyeY);
    // Ceja
    const float by = eyeY + p.browY + blink_ * 3 - lookY_ * 2, bw = 27;
    const float bx = cx + side * 2;
    canvas.columns(bx - bw, bx + bw, line, 1, [&](float x) {
      const float u = (x - bx) / bw;
      const float y = by - side * u * p.browTilt * bw - p.browCurve * (1 - u * u);
      const float t = 4.6f * root(1 - u * u * u * u);
      return Span{y - t, y + t};
    });
  }

  // Boca: labio de arriba curvo y, si abre, un hueco hacia abajo
  const float mx = 160 + hx * 1.35f, my = 199 + hy * 1.2f, w = maxv(p.mouthW, 3.0f);
  const float open = maxv(p.mouthOpen, 0.0f) * (emotion() == SUENO ? 1 + 0.5f * sine(breath_) : 1);
  const float wave = emotion() == MAREADO ? 4.5f : 0;
  auto mouth = [&](float x, float grow) {
    const float u = (x - mx) / (w + 3.6f), arc = 1 - u * u, t = 3.6f * root(arc) + grow;
    const float y = my + p.mouthCurve * arc - p.mouthCurve * 0.5f - (p.mouthCurve < 0 ? open * 0.45f * root(arc) : 0) +
                    (wave ? wave * sine(u * 0.75f + 1) : 0);
    return Span{y - t, y + t + open * root(arc)};
  };
  canvas.columns(mx - w - 3.6f, mx + w + 3.6f, line, 1, [&](float x) { return mouth(x, 0); });
  if (open > 9 && p.mouthCurve > 0) {  // lengua
    canvas.columns(mx - w * 0.6f, mx + w * 0.6f, PINK, 1, [&](float x) {
      const float u = (x - mx) / (w * 0.6f);
      const Span m = mouth(x, -3);
      return Span{maxv(m.top, m.bottom - open * 0.42f * root(1 - u * u)), m.bottom};
    });
  }

  if (wearing == Costume::PATRIAS) {  // bigote
    const float by = my - 21;
    canvas.columns(mx - 38, mx + 38, INK, 1, [&](float x) {
      const float u = (x < mx ? mx - x : x - mx) / 38;
      const float y = by + 5 * sine(u * 0.6f) - 6 * u * u * u;
      const float t = 6.5f * root(1 - u) * (0.55f + 0.45f * minv(u * 5, 1.0f));
      return Span{y - t, y + t};
    });
  } else if (wearing == Costume::MUERTOS) {  // nariz y costuras de calaverita
    canvas.columns(mx - 9, mx + 9, line, 1, [&](float x) {
      const Span h = heartSpan((x - mx) / 9);
      return Span{my - 34 - h.bottom * 11, my - 34 - h.top * 11};
    });
    for (int i = -2; i <= 2; i++) {
      const float x = mx + i * w * 0.42f;
      const Span m = mouth(x, 5);
      canvas.roundRect(x - 1.5f, m.top, 3, m.bottom - m.top, 1.5f, line);
    }
  }

  if (wearing == Costume::CUMPLE) drawCake();

  if (screen_ == DISFRAZ && !reacting_) {
    static const char* const NAMES[] = {"Según la fecha", "Sin disfraz", "Navidad", "Año Nuevo", "14 de febrero",
                                        "Fiestas patrias", "Día de Muertos", "Cumpleaños"};
    Text t;
    if (now_ - touchedAt_ > 2500 && now_ / 2500 % 2) t.add(CAMBIAR " para cambiar");
    else t.add("Disfraz: ").add(NAMES[set_.costume]);
    canvas.roundRect(26, 213, 268, 26, 13, INK);
    canvas.text(kFontChica, (W - Lienzo::textWidth(kFontChica, t.s)) / 2, 232, t.s, CREAM);
  }

  if (screen_ == OJOS && !reacting_) {
    canvas.roundRect(16, 184, 288, 52, 16, INK);
    Text t;
    t.add("Ojos ").add(EYES[set_.eyes].name);
    canvas.text(kFontTexto, (W - Lienzo::textWidth(kFontTexto, t.s)) / 2, 206, t.s, CREAM);
    const char* hint = CAMBIAR " para cambiar";
    canvas.text(kFontChica, (W - Lienzo::textWidth(kFontChica, hint)) / 2, 228, hint, CREAM, 0.85f);
  }

  if (emotion() == SUENO) {  // zzz
    for (int i = 0; i < 3; i++) {
      float t = breath_ + i / 3.0f;
      t -= int(t);
      const float a = t < 0.2f ? t * 5 : 1 - (t - 0.2f) / 0.8f;
      canvas.text(i == 1 ? kFontChica : kFontTexto, int(262 + t * 26 + sine(t) * 5), int(66 - t * 34), "z", CREAM, a * 0.85f);
    }
  }

  if (phase_ != Phase::LISTO && screen_ == CARA) {  // avance del pomodoro
    const float left = float(int32_t(phaseEnd_ - now_)) / phaseLength_;
    canvas.roundRect(20, 231, 280, 5, 2.5f, line, 0.25f);
    canvas.roundRect(20, 231, maxv(280 * clampv(1 - left, 0.0f, 1.0f), 5.0f), 5, 2.5f, line);
  }

  if (greeting() && screen_ == CARA) {
    Text t;
    t.add(greet_ == Greet::HOLA ? "¡Hola! Soy " : greet_ == Greet::NACE ? "¡Ya nací! Soy " : "").add(name_);
    const float w = Lienzo::textWidth(kFontTexto, t.s) + 32;
    canvas.roundRect((W - w) / 2, 206, w, 32, 16, INK);
    canvas.text(kFontTexto, int((W - w) / 2) + 16, 229, t.s, CREAM);
  }

  if (low_ && screen_ != OJOS && screen_ != DISFRAZ) {
    canvas.roundRect(6, 6, 82, 23, 11, INK);
    canvas.roundRect(14, 11, 26, 13, 4, CREAM);
    canvas.roundRect(40, 15, 3, 5, 1, CREAM);
    canvas.roundRect(16, 13, 22, 9, 2, INK);
    canvas.roundRect(17, 14, maxv(percent_ * 0.2f, 2.0f), 7, 1, hex(0xEC5B4B));
    Text t;
    t.add(percent_).add("%");
    canvas.text(kFontChica, 48, 23, t.s, CREAM);
  }

  const Rect drawn = canvas.touched;
  Rect dirty = cleaned;
  dirty.add(drawn);
  previous_ = drawn;
  return dirty;
}

// ---------- tablero ----------
static const char* const MONTHS[] = {"enero", "febrero", "marzo", "abril", "mayo", "junio", "julio",
                                     "agosto", "septiembre", "octubre", "noviembre", "diciembre"};
void App::drawWeatherIcon(int cx, int cy, Color paper, int code, bool day) {
  const Color sun = hex(0xFFC043), moon = hex(0xF6E7B0), cloud = hex(0xFFFFFF), drop = hex(0x8FD3FF);
  const bool clear = code <= 1, partly = code == 2 || code == 1;
  auto star = [&](float x, float y, float r) {
    if (day) {
      canvas.ellipse(x, y, r, r, sun);
      for (int i = 0; i < 8; i++)
        canvas.ellipse(x + sine(i / 8.0f) * r * 1.5f, y + sine(i / 8.0f + 0.25f) * r * 1.5f, r * 0.17f, r * 0.17f, sun);
    } else {
      canvas.ellipse(x, y, r * 1.15f, r * 1.15f, moon);
      canvas.ellipse(x + r * 0.55f, y - r * 0.3f, r * 0.95f, r * 0.95f, paper);
    }
  };
  auto puff = [&](float x, float y, float k, Color c) {
    canvas.ellipse(x - 13 * k, y + 1 * k, 11 * k, 11 * k, c);
    canvas.ellipse(x + 1 * k, y - 7 * k, 15 * k, 15 * k, c);
    canvas.ellipse(x + 16 * k, y + 2 * k, 10 * k, 10 * k, c);
    canvas.roundRect(x - 24 * k, y, 50 * k, 12 * k, 6 * k, c);
  };
  if (clear) {
    star(cx, cy, 16);
    if (partly) puff(cx + 12, cy + 14, 0.5f, cloud);
  } else if (partly) {
    star(cx - 9, cy - 9, 13);
    puff(cx + 4, cy + 8, 0.85f, cloud);
  } else if (code == 3) {
    puff(cx + 9, cy - 8, 0.7f, mix(paper, cloud, 0.55f));
    puff(cx - 3, cy + 7, 0.95f, cloud);
  } else if (code == 45 || code == 48) {
    for (int i = 0; i < 4; i++)
      canvas.roundRect(cx - 24 + (i & 1) * 8, cy - 19 + i * 11, 42, 5, 2.5f, cloud);
  } else {
    const bool snow = (code >= 71 && code <= 77) || code == 85 || code == 86;
    puff(cx, cy - 7, 0.95f, cloud);
    if (code >= 95) {
      canvas.triangle(cx + 3, cy + 4, cx - 8, cy + 18, cx + 3, cy + 17, sun);
      canvas.triangle(cx - 2, cy + 15, cx + 9, cy + 14, cx - 3, cy + 29, sun);
    } else {
      for (int i = -1; i <= 1; i++) {
        const float x = cx + i * 13, y = cy + 17 + (i ? 0 : 5);
        if (snow) canvas.ellipse(x, y, 3.2f, 3.2f, cloud);
        else canvas.ellipse(x, y, 2.3f, code <= 57 ? 3 : 5, drop);
      }
    }
  }
}

Rect App::drawBoard() {
  static const char* const DAYS[] = {"domingo", "lunes", "martes", "miércoles", "jueves", "viernes", "sábado"};
  // Solo se redibuja si cambia algo visible
  Text key;
  key.add(clock_.valid).add(clock_.hour, 2).add(clock_.minute, 2).add(clock_.day, 2).add(clock_.month, 2);
  key.add(clock_.weekday).add(" ").add(int(wifi_)).add(weather_.valid).add(weather_.day).add(" ");
  key.add(weather_.temp).add(" ").add(weather_.max).add(" ").add(weather_.min).add(" ").add(weather_.rain);
  key.add(" ").add(weather_.code).add(" ").add(weather_.tomorrowMax).add(" ").add(weather_.tomorrowMin);
  key.add(" ").add(weather_.tomorrowRain).add(" ").add(weather_.tomorrowCode);
  // La tarjeta se turna cada 6 s: hoy, paraguas si va a llover, y manana
  enum { HOY, PARAGUAS, MANANA } cards[3], card_ = HOY;
  int count = 0;
  cards[count++] = HOY;
  if (weather_.rain >= 50) cards[count++] = PARAGUAS;
  if (weather_.hasTomorrow) cards[count++] = MANANA;
  if (weather_.valid) card_ = cards[now_ / 6000 % count];
  key.add(" ").add(int(card_));
  const bool party = clock_.valid && set_.birthday.month && daysTo(set_.birthday) == 0 && now_ / 5000 % 2;
  key.add(party ? "F" : "");
  bool same = !redraw_;
  for (int i = 0; i <= key.n; i++) {
    if (boardKey_[i] != key.s[i]) same = false;
    boardKey_[i] = key.s[i];
  }
  if (same) return Rect();
  redraw_ = false;

  const bool dark = night();
  const Color paper = dark ? hex(0x141A33) : hex(0xFFF1D6);
  const Color ink = dark ? hex(0xF4E9D2) : INK;
  const Color card = dark ? hex(0x26305C) : hex(0x237F78);
  canvas.touched = Rect();
  canvas.clear(paper);

  // Hora en formato de 12 horas; los dos puntos quedan siempre en el mismo lugar
  Text hour, minute;
  if (clock_.valid) {
    hour.add((clock_.hour + 11) % 12 + 1);
    minute.add(clock_.minute, 2);
  } else {
    hour.add("--");
    minute.add("--");
  }
  const int wh = Lienzo::textWidth(kFontHora, hour.s), wc = Lienzo::textWidth(kFontHora, ":");
  const int wm = Lienzo::textWidth(kFontHora, minute.s);
  const int suffix = clock_.valid ? 36 : 0;
  int x = (W - wh - wc - wm - suffix) / 2;
  x = canvas.text(kFontHora, x, 104, hour.s, ink);
  x = canvas.text(kFontHora, x, 96, ":", dark ? hex(0x8C9BE0) : hex(0xEC5B4B));
  x = canvas.text(kFontHora, x, 104, minute.s, ink);
  if (clock_.valid) canvas.text(kFontTexto, x + 4, 104, clock_.hour < 12 ? "am" : "pm", ink, 0.7f);

  Text date;
  if (party) {
    date.add("¡Feliz cumpleaños!");
  } else if (clock_.valid) {
    date.add(DAYS[clock_.weekday % 7]).add(" ").add(clock_.day).add(" de ").add(MONTHS[(clock_.month + 11) % 12]);
  } else {
    date.add(wifi_ == Wifi::SIN_CONFIGURAR ? "Falta configurar el WiFi" : "Buscando la hora...");
  }
  canvas.text(kFontTexto, (W - Lienzo::textWidth(kFontTexto, date.s)) / 2, 140, date.s, ink);

  canvas.roundRect(10, 158, 300, 72, 18, card);
  if (weather_.valid) {
    const bool today = card_ != MANANA;
    if (card_ == PARAGUAS) {
      const Color cloth = hex(0xF2607A);
      canvas.columns(24, 76, cloth, 1, [&](float x) {
        const float u = (x - 50) / 26, scallop = (x - 24) / 17.34f;
        return Span{194 - 25 * root(1 - u * u), 194 - 5 * sine((scallop - int(scallop)) * 0.5f)};
      });
      canvas.roundRect(48.5f, 166, 3, 47, 1.5f, CREAM);
      canvas.ellipse(46, 212, 5.5f, 5, CREAM);
      canvas.ellipse(46, 210.5f, 2.6f, 3.5f, card);
      canvas.text(kFontTexto, 90, 189, "Lleva paraguas", CREAM);
      Text d;
      d.add(weather_.rain).add("% de lluvia hoy");
      canvas.text(kFontChica, 90, 214, d.s, CREAM, 0.85f);
    } else {
      const int code = today ? weather_.code : weather_.tomorrowCode;
      drawWeatherIcon(50, 193, card, code, today ? weather_.day : true);
      Text t;
      t.add(today ? weather_.temp : weather_.tomorrowMax).add("°");
      const int tx = canvas.text(kFontTemp, 90, 211, t.s, CREAM) + 8;
      const int sx = maxv(tx, 160);
      Text sky;
      sky.add(today ? weatherText(code) : "Mañana");
      const bool fits = sx + Lienzo::textWidth(kFontTexto, sky.s) <= 300;
      canvas.text(fits ? kFontTexto : kFontChica, sx, 189, sky.s, CREAM);
      Text d;
      d.add(today ? weather_.min : weather_.tomorrowMin).add("° a ").add(today ? weather_.max : weather_.tomorrowMax);
      d.add("° · ").add(today ? weather_.rain : weather_.tomorrowRain).add("%");
      const int dx = canvas.text(kFontChica, sx, 214, d.s, CREAM, 0.85f);
      canvas.ellipse(dx + 9, 210, 3.6f, 4.2f, hex(0x8FD3FF));
      canvas.triangle(dx + 5.8f, 208, dx + 12.2f, 208, dx + 9, 201, hex(0x8FD3FF));
    }
  } else {
    const char* title = "Sin clima por ahora";
    const char* hint = "Zapopan · reintentando";
    if (wifi_ == Wifi::SIN_CONFIGURAR) title = "Sin WiFi", hint = "Configúralo desde la página";
    if (wifi_ == Wifi::SIN_SENAL) title = "Sin conexión", hint = "Buscando tu red WiFi";
    if (wifi_ == Wifi::CONECTANDO) title = "Conectando...", hint = "Un momento";
    canvas.text(kFontTexto, 30, 189, title, CREAM);
    canvas.text(kFontChica, 30, 214, hint, CREAM, 0.85f);
  }
  // Punto rojo: el WiFi se cayo (hora y clima pueden estar viejos)
  if (wifi_ != Wifi::CONECTADO) canvas.ellipse(306, 14, 5, 5, hex(0xEC5B4B));
  return canvas.touched;
}

// ---------- pomodoro ----------
static constexpr uint32_t MESSAGE_MS = 300000;

void App::focus(bool start) {
  ring_ = false;
  if (!start) phase_ = Phase::LISTO;
  else if (phase_ == Phase::LISTO) startPhase(Phase::TRABAJO, 25);
}

void App::startPhase(Phase p, uint32_t minutes) {
  phase_ = p;
  phaseLength_ = minutes * 60000;
  phaseEnd_ = now_ + phaseLength_;
}

void App::alert(Screen s, uint32_t ms) {
  alerting_ = true;
  alertScreen_ = s;
  alertUntil_ = now_ + ms;
  reacting_ = false;
  play(s == POMODORO ? Sound::TERMINO : Sound::RECORDATORIO);
}

void App::stepPomodoro() {
  if (alerting_ && int32_t(now_ - alertUntil_) >= 0) {
    alerting_ = false;
    if (!reacting_) react(alertScreen_ != POMODORO || phase_ == Phase::DESCANSO ? FELIZ : SORPRENDIDO, 4000);
  }
  if (phase_ != Phase::LISTO && int32_t(now_ - phaseEnd_) >= 0) {
    if (phase_ == Phase::TRABAJO) {
      done_++;
      startPhase(Phase::DESCANSO, done_ % 4 ? 5 : 15);
    } else {
      phase_ = Phase::LISTO;  // el siguiente lo empieza la persona
    }
    ring_ = true;
  }
  if (mail_ && !configuring()) {
    mail_ = false;
    messageKey_ = -1;
    redraw_ = true;
    alert(MENSAJE, MESSAGE_MS);
  }
  if (ring_ && !configuring() && !(alerting_ && alertScreen_ == MENSAJE)) {
    ring_ = false;
    alert(POMODORO, 10000);
  }
}

Rect App::drawPomodoro() {
  const uint32_t left = phase_ == Phase::LISTO ? 25 * 60000 : phaseEnd_ - now_;
  const int seconds = int((left + 999) / 1000);
  const bool flash = alerting_ && (alertUntil_ - now_) / 500 % 2;  // parpadeo lento
  const int key = seconds * 100 + int(phase_) * 16 + alerting_ * 8 + flash * 4 + done_ % 4;
  if (!redraw_ && key == pomodoroKey_) return Rect();
  pomodoroKey_ = key;
  redraw_ = false;

  const Color paper = phase_ == Phase::TRABAJO ? hex(0xA83238) : phase_ == Phase::DESCANSO ? hex(0x237F78) : INK;
  const Color back = flash ? hex(0xFFC043) : paper, ink = flash ? INK : CREAM;
  canvas.touched = Rect();
  canvas.clear(back);
  auto center = [&](const Font& f, int y, const char* t, float alpha = 1) {
    canvas.text(f, (W - Lienzo::textWidth(f, t)) / 2, y, t, ink, alpha);
  };
  const char* title = phase_ == Phase::TRABAJO ? "A concentrarse" : phase_ == Phase::DESCANSO ? "Descanso" : "Concentración";
  if (alerting_) title = phase_ == Phase::DESCANSO ? "¡Bien! Toca descansar" : "Se acabó el descanso";
  center(kFontTexto, 40, title);

  Text minutes, secs;
  minutes.add(seconds / 60, 2);
  secs.add(seconds % 60, 2);
  const int wm = Lienzo::textWidth(kFontHora, minutes.s), wc = Lienzo::textWidth(kFontHora, ":");
  int x = (W - wm - wc - Lienzo::textWidth(kFontHora, secs.s)) / 2;
  x = canvas.text(kFontHora, x, 144, minutes.s, ink);
  x = canvas.text(kFontHora, x, 136, ":", ink);
  canvas.text(kFontHora, x, 144, secs.s, ink);

  canvas.roundRect(30, 166, 260, 10, 5, ink, 0.25f);
  if (phase_ != Phase::LISTO)
    canvas.roundRect(30, 166, maxv(260 * (1 - float(left) / phaseLength_), 10.0f), 10, 5, ink);
  // Un punto por pomodoro terminado; al cuarto toca descanso largo
  const int full = done_ && done_ % 4 == 0 && phase_ == Phase::DESCANSO ? 4 : done_ % 4;
  for (int i = 0; i < 4; i++) canvas.ellipse(130 + i * 20, 194, 5, 5, ink, i < full ? 1 : 0.25f);
  center(kFontChica, 226, alerting_ ? SEGUIR " para seguir"
                          : phase_ == Phase::LISTO ? CAMBIAR " para empezar" : DETENER " para detener", 0.85f);
  return canvas.touched;
}

// ---------- recordatorios ----------
static const char* const REMIND_TITLE[] = {"Toma agua", "Estírate", "Descansa la vista"};
static const char* const REMIND_HINT[] = {"Un vasito y sigues", "Párate y mueve los brazos", "Mira algo lejos 20 segundos"};

static constexpr uint32_t REMIND_MS = 120000;

void App::stepReminders() {
  if (set_.reminders && int32_t(now_ - remindAt_) >= 0) due_ = true;
  if (!due_) return;
  // Solo sale sobre el monito, y no justo cuando la persona esta usando BOOT
  if (screen_ != CARA || pressed_ || finger_ || now_ - touchedAt_ < 5000 || greeting()) return;
  // No interrumpe el trabajo del pomodoro, el sueno ni otro aviso: espera a que terminen
  if (alerting_ || reacting_ || phase_ == Phase::TRABAJO || night() || faceDown_) return;
  kind_ = (kind_ + 1) % 3;
  due_ = false;
  remindAt_ = now_ + set_.reminders * 60000u;
  alert(RECORDATORIOS, REMIND_MS);  // se queda hasta que toquen BOOT, maximo 2 minutos
}

void App::drawReminderIcon(int kind, float cx, float cy, Color ink) {
  auto stroke = [&](float x0, float y0, float x1, float y1, float r) {
    for (int i = 0; i <= 14; i++) canvas.ellipse(mix(x0, x1, i / 14.0f), mix(y0, y1, i / 14.0f), r, r, ink);
  };
  if (kind == 0) {  // vaso con agua
    auto glass = [&](float grow, float top, Color c) {
      const float w = 30 + grow, b = 21 + grow;
      canvas.columns(cx - w, cx + w, c, 1, [&](float x) {
        const float d = x < cx ? cx - x : x - cx;
        return Span{cy + top, d < b ? cy + 42 + grow : cy + 42 + grow - (d - b) / (w - b) * (84 + grow)};
      });
    };
    glass(4, -44, ink);
    glass(0, -44, hex(0xDDF3FF));
    glass(0, -18, hex(0x4FB4F0));
  } else if (kind == 1) {  // monito estirandose
    canvas.ellipse(cx, cy - 24, 12, 12, ink);
    stroke(cx, cy - 6, cx, cy + 16, 6);
    stroke(cx, cy - 2, cx - 25, cy - 38, 4);
    stroke(cx, cy - 2, cx + 25, cy - 38, 4);
    stroke(cx, cy + 16, cx - 14, cy + 42, 4.5f);
    stroke(cx, cy + 16, cx + 14, cy + 42, 4.5f);
  } else {  // ojo cerrado
    canvas.columns(cx - 40, cx + 40, ink, 1, [&](float x) {
      const float u = (x - cx) / 40, y = cy - 6 + 22 * (1 - u * u);
      return Span{y - 4, y + 4};
    });
    for (int k = -2; k <= 2; k++) {
      const float u = k * 0.4f, y = cy - 6 + 22 * (1 - u * u);
      stroke(cx + u * 40, y, cx + u * 52, y + 16 - (k < 0 ? -k : k) * 2, 3);
    }
  }
}

Rect App::drawReminders() {
  const uint32_t rest = alertUntil_ - now_;
  const bool flash = alerting_ && rest > REMIND_MS - 12000 && rest / 500 % 2;  // luego se queda fijo
  const int32_t wait = remindAt_ - now_;
  const int left = set_.reminders && wait > 0 ? (wait + 59999) / 60000 : 0;
  const int key = left * 1000 + set_.reminders * 8 + kind_ * 2 + (flash ? 1 : 0) + alerting_ * 1000000;
  if (!redraw_ && key == remindersKey_) return Rect();
  remindersKey_ = key;
  redraw_ = false;

  const Color back = flash ? hex(0xFFC043) : hex(0x2F5DA8), ink = flash ? INK : CREAM;
  canvas.touched = Rect();
  canvas.clear(back);
  auto center = [&](const Font& f, int y, const char* t, float alpha = 1) {
    canvas.text(f, (W - Lienzo::textWidth(f, t)) / 2, y, t, ink, alpha);
  };
  if (alerting_) {
    drawReminderIcon(kind_, 160, 84, ink);
    center(kFontTexto, 170, REMIND_TITLE[kind_]);
    center(kFontChica, 196, REMIND_HINT[kind_], 0.9f);
    center(kFontChica, 226, SEGUIR " cuando lo hagas", 0.8f);
    return canvas.touched;
  }
  center(kFontTexto, 40, "Recordatorios");
  if (set_.reminders) {
    Text n, next;
    n.add(set_.reminders);
    const int w = Lienzo::textWidth(kFontHora, n.s) + 8 + Lienzo::textWidth(kFontTexto, "min");
    const int x = canvas.text(kFontHora, (W - w) / 2, 144, n.s, ink);
    canvas.text(kFontTexto, x + 8, 144, "min", ink);
    if (left) next.add("El siguiente en ").add(left).add(" min");
    else next.add("El siguiente, en cuanto se pueda");
    center(kFontChica, 184, next.s, 0.9f);
  } else {
    center(kFontTexto, 108, "Apagados");
    center(kFontChica, 142, "Agua, estirarte y descansar", 0.85f);
    center(kFontChica, 164, "la vista cada cierto tiempo", 0.85f);
  }
  center(kFontChica, 226, set_.reminders ? CAMBIAR " para cambiar" : CAMBIAR " para prenderlos", 0.85f);
  return canvas.touched;
}

// ---------- fechas: cumpleanos y cuenta regresiva ----------
static int dayNumber(int y, int m, int d) {  // dias corridos del calendario
  y -= m <= 2;
  const int era = y / 400, yoe = y - era * 400;
  const int doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  return era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy;
}

int App::daysTo(Date d) const {
  const int today = dayNumber(clock_.year, clock_.month, clock_.day);
  // Un 29 de febrero se celebra el 28 en los anos que no lo tienen
  auto on = [&](int y) {
    const bool leap = (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
    return dayNumber(y, d.month, d.month == 2 && d.day == 29 && !leap ? 28 : d.day);
  };
  const int left = on(clock_.year) - today;
  return left >= 0 ? left : on(clock_.year + 1) - today;
}

void App::drawCake() {
  const float x = 284, y = 206;
  canvas.roundRect(x - 26, y - 4, 52, 6, 3, hex(0xFFFDF8));
  canvas.roundRect(x - 21, y - 26, 42, 24, 4, hex(0xF7C6D4));
  canvas.roundRect(x - 21, y - 16, 42, 4, 0, hex(0xE0508F));
  for (int i = 0; i < 5; i++) canvas.ellipse(x - 17 + i * 8.5f, y - 25, 5, 4.5f, hex(0xFFFDF8));
  canvas.roundRect(x - 2, y - 42, 4, 15, 1, hex(0x4FB4F0));
  const float flicker = sine(float(now_ % 700) / 700);
  canvas.ellipse(x + flicker, y - 47, 4, 6 + flicker, hex(0xF28C28));
  canvas.ellipse(x + flicker * 0.6f, y - 45, 2, 3, hex(0xFFF1A8));
}

Rect App::drawDate() {
  const bool birthday = screen_ == CUMPLE;
  const Date d = slot();
  const int days = clock_.valid && d.month ? daysTo(d) : -1;
  if (!redraw_ && days == dateKey_) return Rect();
  dateKey_ = days;
  redraw_ = false;

  canvas.touched = Rect();
  canvas.clear(birthday ? hex(0x7A3FA6) : hex(0x14667A));
  auto center = [&](const Font& f, int x, int y, const char* t, Color c, float alpha = 1) {
    canvas.text(f, x - Lienzo::textWidth(f, t) / 2, y, t, c, alpha);
  };
  center(kFontTexto, 160, 36, birthday ? "Cumpleaños" : "Cuenta regresiva", CREAM);

  if (edit_) {
    auto field = [&](float x, float w, bool active, const char* label) {
      center(kFontChica, int(x + w / 2), 76, label, CREAM, active ? 1 : 0.6f);
      canvas.roundRect(x, 86, w, 62, 16, CREAM, active ? 1 : 0.2f);
    };
    field(24, 170, edit_ == 1, "Mes");
    center(kFontTexto, 109, 125, draft_.month ? MONTHS[draft_.month - 1] : "quitar fecha", edit_ == 1 ? INK : CREAM);
    if (draft_.month) {
      Text n;
      n.add(draft_.day);
      field(206, 90, edit_ == 2, "Día");
      center(kFontTemp, 251, 135, n.s, edit_ == 2 ? INK : CREAM);
    }
    center(kFontChica, 160, 194, "Toque corto: cambiar", CREAM, 0.9f);
    center(kFontChica, 160, 220, edit_ == 1 && draft_.month ? "Mantenlo: pasar al día" : "Mantenlo: guardar", CREAM, 0.9f);
    return canvas.touched;
  }

  Text when;
  if (d.month) when.add(d.day).add(" de ").add(MONTHS[d.month - 1]);
  if (!d.month) {
    center(kFontTexto, 160, 112, "Sin fecha", CREAM);
    center(kFontChica, 160, 146, birthday ? "Ese día saldrá con pastel" : "Un viaje, una fiesta, lo que sea", CREAM, 0.85f);
  } else if (days < 0) {
    center(kFontTexto, 160, 112, when.s, CREAM);
    center(kFontChica, 160, 146, "Necesito WiFi para saber qué día es", CREAM, 0.85f);
  } else if (days == 0) {
    center(kFontTexto, 160, 116, birthday ? "¡Feliz cumpleaños!" : "¡Es hoy!", CREAM);
    center(kFontChica, 160, 150, when.s, CREAM, 0.85f);
  } else {
    Text n, line;
    n.add(days);
    line.add(days == 1 ? "día para el " : "días para el ").add(when.s);
    center(kFontHora, 160, 142, n.s, CREAM);
    center(kFontTexto, 160, 182, line.s, CREAM);
  }
  center(kFontChica, 160, 226, d.month ? CAMBIAR " para cambiarla" : CAMBIAR " para elegirla", CREAM, 0.7f);
  return canvas.touched;
}

// ---------- pila ----------
Rect App::drawBattery() {
  const int volts = int(millivolts_ / 10 + 0.5f);  // centesimas
  const int key = (percent_ + 1) * 2000 + volts * 2 + low_;
  if (!redraw_ && key == batteryKey_) return Rect();
  batteryKey_ = key;
  redraw_ = false;

  canvas.touched = Rect();
  canvas.clear(low_ ? hex(0x8E2F3C) : hex(0x246B4A));
  auto center = [&](const Font& f, int y, const char* t, float alpha = 1) {
    canvas.text(f, (W - Lienzo::textWidth(f, t)) / 2, y, t, CREAM, alpha);
  };
  center(kFontTexto, 36, "Pila");
  canvas.roundRect(76, 56, 160, 84, 18, CREAM);
  canvas.roundRect(240, 82, 10, 32, 4, CREAM);
  canvas.roundRect(83, 63, 146, 70, 12, low_ ? hex(0x5E1C28) : hex(0x17462F));
  if (percent_ < 0) {
    center(kFontTexto, 176, "Sin pila");
    center(kFontChica, 204, "Funciona conectado por USB", 0.85f);
    return canvas.touched;
  }
  canvas.roundRect(89, 69, maxv(percent_ * 1.34f, 8.0f), 58, 8,
                   low_ ? hex(0xEC5B4B) : percent_ < 50 ? hex(0xE39A1F) : hex(0x3FAF6C));
  Text n, detail;
  n.add(percent_);
  const int nw = Lienzo::textWidth(kFontTemp, n.s) + 3 + Lienzo::textWidth(kFontTexto, "%");
  canvas.text(kFontTexto, canvas.text(kFontTemp, 156 - nw / 2, 115, n.s, CREAM) + 3, 115, "%", CREAM);
  center(kFontTexto, 176, low_ ? "Conéctame para cargar" : percent_ < 50 ? "Todavía aguanta" : "Va muy bien");
  detail.add(volts / 100).add(".").add(volts % 100, 2).add(" volts · aproximado");
  center(kFontChica, 204, detail.s, 0.85f);
  return canvas.touched;
}

// ---------- sonido ----------
Rect App::drawSound() {
  if (!redraw_ && set_.volume == soundKey_) return Rect();
  soundKey_ = set_.volume;
  redraw_ = false;
  canvas.touched = Rect();
  canvas.clear(hex(0x5B3FA0));
  auto center = [&](const Font& f, int y, const char* t, float alpha = 1) {
    canvas.text(f, (W - Lienzo::textWidth(f, t)) / 2, y, t, CREAM, alpha);
  };
  center(kFontTexto, 36, "Sonido");
  const float on = set_.volume ? 1 : 0.35f;
  canvas.roundRect(82, 88, 24, 36, 5, CREAM, on);
  canvas.columns(108, 134, CREAM, on, [&](float x) {
    const float h = 14 + (x - 108) * 0.9f;
    return Span{106 - h, 106 + h};
  });
  for (int i = 0; i < 3; i++) {
    const float h = 28 + i * 22;
    canvas.roundRect(156 + i * 30, 106 - h / 2, 14, h, 7, CREAM, i < set_.volume ? 1 : 0.2f);
  }
  static const char* const LEVELS[] = {"Sin sonido", "Bajito", "Normal", "Fuerte"};
  center(kFontTexto, 178, LEVELS[set_.volume]);
  center(kFontChica, 204, "De noche no hace ruido", 0.85f);
  center(kFontChica, 226, CAMBIAR " para cambiar", 0.7f);
  return canvas.touched;
}

// ---------- celular ----------
void App::setLink(const char* url) {
  bool same = true;
  int n = 0;
  for (; url[n] && n < QR_BYTES; n++) same &= link_[n] == url[n], link_[n] = url[n];
  same &= link_[n] == 0;
  link_[n] = 0;
  if (!same && screen_ == CELULAR) redraw_ = true;
}

Rect App::drawPhone() {
  if (!redraw_) return Rect();
  redraw_ = false;
  canvas.touched = Rect();
  canvas.clear(hex(0x4B3A8C));
  bool code[QR_SIZE][QR_SIZE] = {};
  if (!link_[0] || !makeQr(link_, code)) {
    auto center = [&](const Font& f, int y, const char* t, float alpha) {
      canvas.text(f, (W - Lienzo::textWidth(f, t)) / 2, y, t, CREAM, alpha);
    };
    center(kFontTexto, 40, "Celular", 1);
    center(kFontTexto, 112, "Primero necesito WiFi", 1);
    center(kFontChica, 146, "Ponlo desde la página", 0.85f);
    return canvas.touched;
  }
  // 4 modulos de margen, como pide el estandar. Va en pixeles enteros, sin agrandar, para que
  // salga nitido; en la redonda queda al centro.
  constexpr int M = ROUND ? 8 : 6;
  constexpr int QX = ROUND ? (PW - QR_SIZE * M) / 2 : 33, QY = QX, EDGE = 4 * M;
  canvas.fill({QX - EDGE, QY - EDGE, QX + QR_SIZE * M + EDGE, QY + QR_SIZE * M + EDGE}, hex(0xFFFFFF));
  for (int y = 0; y < QR_SIZE; y++)
    for (int x = 0; x < QR_SIZE; x++)
      if (code[y][x]) canvas.fill({QX + x * M, QY + y * M, QX + x * M + M, QY + y * M + M}, hex(0x000000));
  if (ROUND) {
    auto center = [&](const Font& f, int y, const char* t) {
      canvas.text(f, (W - Lienzo::textWidth(f, t)) / 2, y, t, CREAM);
    };
    center(kFontTexto, -14, "Celular");
    center(kFontChica, 262, "Escanea en el mismo WiFi");
    return canvas.touched;
  }
  auto side = [&](const Font& f, int y, const char* t, float alpha) {
    canvas.text(f, 275 - Lienzo::textWidth(f, t) / 2, y, t, CREAM, alpha);
  };
  side(kFontTexto, 50, "Celular", 1);
  side(kFontChica, 92, "Escanea", 0.9f);
  side(kFontChica, 113, "con la", 0.9f);
  side(kFontChica, 134, "cámara", 0.9f);
  side(kFontChica, 184, "Mismo", 0.7f);
  side(kFontChica, 205, "WiFi", 0.7f);
  return canvas.touched;
}

void App::message(const char* text) {
  cleanText(text, message_, MESSAGE_LETTERS);
  mail_ = message_[0] != 0;
}

Rect App::drawMessage() {
  const uint32_t rest = alertUntil_ - now_;
  const bool flash = rest > MESSAGE_MS - 6000 && rest / 500 % 2;
  if (!redraw_ && messageKey_ == flash) return Rect();
  messageKey_ = flash;
  redraw_ = false;
  canvas.touched = Rect();
  canvas.clear(flash ? hex(0xFFC043) : hex(0xE0508F));
  canvas.roundRect(12, 12, 296, 176, 24, CREAM);
  canvas.triangle(56, 184, 96, 184, 60, 212, CREAM);

  // Se parte en renglones por palabras; una palabra enorme se corta donde quepa
  Text lines[5];
  int count = 0;
  for (const char* p = message_; *p && count < 5;) {
    Text& line = lines[count];
    const char* end = p;  // hasta donde cabe
    const char* word = nullptr;
    while (*end) {
      const char* next = end + 1;
      while ((uint8_t(*next) & 0xC0) == 0x80) next++;
      const int before = line.n;
      for (const char* c = end; c < next && line.n < 95; c++) line.s[line.n++] = *c;
      line.s[line.n] = 0;
      if (Lienzo::textWidth(kFontTexto, line.s) > 264) {
        line.s[line.n = before] = 0;
        break;
      }
      if (*end == ' ') word = end;
      end = next;
    }
    if (*end && *end != ' ' && word) {
      line.s[line.n = int(word - p)] = 0;
      end = word;
    }
    p = end;
    while (*p == ' ') p++;
    count++;
  }
  int y = 100 - (count - 1) * 15 + 8;
  for (int i = 0; i < count; i++, y += 30)
    canvas.text(kFontTexto, (W - Lienzo::textWidth(kFontTexto, lines[i].s)) / 2, y, lines[i].s, INK);
  const char* hint = SEGUIR " para quitarlo";
  canvas.text(kFontChica, 300 - Lienzo::textWidth(kFontChica, hint), 220, hint, flash ? INK : CREAM, 0.9f);
  return canvas.touched;
}

}  // namespace monito
