#include "monito.h"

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
    if (!longDone_) setScreen(screen_ == CARA ? TABLERO : CARA);
  }
  if (pressed_ && !longDone_ && ms - pressedAt_ >= 1000) {
    longDone_ = true;
    setEmotion(Emotion((emotion() + 1) % EMOTION_COUNT));
    if (screen_ != CARA) setScreen(CARA);  // para que se vea el cambio
  }
}

void App::motion(float x, float y, float z, uint32_t ms) {
  now_ = ms;
  if (!moved_) {
    moved_ = true;
    gravity_ = resting_ = {x, y, z};
    motionAt_ = ms;
    return;
  }
  const float dt = clampv(float(ms - motionAt_) / 1000.0f, 0.0f, 0.1f);
  motionAt_ = ms;
  auto follow = [](Vec& v, float vx, float vy, float vz, float k) {
    v.x += (vx - v.x) * k, v.y += (vy - v.y) * k, v.z += (vz - v.z) * k;
  };
  follow(gravity_, x, y, z, minv(dt / 0.12f, 1.0f));
  const float jx = x - gravity_.x, jy = y - gravity_.y, jz = z - gravity_.z;
  shake_ += (root(jx * jx + jy * jy + jz * jz) - shake_) * minv(dt / 0.35f, 1.0f);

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
  if (awake_ && int32_t(ms - awakeUntil_) >= 0) awake_ = false;
  sleeping_ = night() && !awake_;
  if (reacting_ && int32_t(ms - reactUntil_) >= 0) {
    reacting_ = false;
    if (reaction_ == MAREADO) react(ENOJADO, 3000);  // se le pasa el mareo y reclama
  }
  stepFace(dt);
  // Si reacciona estando en el tablero, se asoma la cara y luego regresa el tablero
  const bool face = screen_ == CARA || reacting_;
  if (face != faceShown_) redraw_ = true;
  faceShown_ = face;
  return face ? drawFace() : drawBoard();
}

// ---------- animacion ----------
void App::stepFace(float dt) {
  const Emotion e = emotion();
  const Look& goal = LOOKS[e];

  // Resortes: rebotan un poco al cambiar de emocion. Pasos cortos para que sean estables.
  float* x = reinterpret_cast<float*>(&pose_);
  float* v = reinterpret_cast<float*>(&speed_);
  const float* g = reinterpret_cast<const float*>(&goal.pose);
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
    } else if (random(0, 1) < 0.35f) {
      goalX_ = goalY_ = 0, lookWait_ = random(1, 2.6f);
    } else {
      goalX_ = random(-1, 1), goalY_ = random(-0.8f, 0.8f), lookWait_ = random(0.7f, 2.4f);
    }
  }
  if (leaning_ && e != SUENO && e != MAREADO) goalX_ = leanX_, goalY_ = leanY_, lookWait_ = 0.4f;
  if (e == MAREADO) goalX_ = sine(spin_) * 0.6f, goalY_ = sine(spin_ + 0.25f) * 0.6f, lookWait_ = 0.4f;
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
void App::drawEye(int side, float cx, float cy) {
  const Pose& p = pose_;
  const float rx = p.eyeW + blink_ * 2, ry = p.eyeH;
  const Color lidColor = mix(skin_, INK, 0.24f);
  auto edge = [&](float x, float r1, float r2) {
    const float u = (x - cx) / r1;
    return r2 * root(1 - u * u);
  };
  const float lid = maxv(p.lid, mix(p.lid, 0.86f, blink_));
  // Linea del parpado en cada columna: altura + inclinacion + un poco de curva
  auto lidY = [&](float x) {
    const float u = (x - cx) / rx;
    return cy - ry + 2 * ry * lid - side * u * p.lidTilt * ry * (1 - blink_) +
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
    disc(0, 0, p.pupil, INK);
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

Rect App::drawFace() {
  const uint16_t skin = rgb565(skin_);
  const bool all = redraw_ || skin != drawnSkin_;
  canvas.touched = Rect();
  if (all) canvas.fill({0, 0, W, H}, skin_);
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
  const float hx = lookX_ * 7, hy = lookY_ * 4 + bob;  // la cabeza sigue un poco a los ojos
  const float eyeY = 112 + hy;

  for (int side = -1; side <= 1; side += 2) {
    const float cx = 160 + side * 63 + hx;
    canvas.ellipse(160 + side * 116 + hx * 1.2f, 180 + hy, 19, 10.5f, mix(skin_, PINK, 0.75f), p.blush * 0.8f);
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

  if (emotion() == SUENO) {  // zzz
    for (int i = 0; i < 3; i++) {
      float t = breath_ + i / 3.0f;
      t -= int(t);
      const float a = t < 0.2f ? t * 5 : 1 - (t - 0.2f) / 0.8f;
      canvas.text(i == 1 ? kFontChica : kFontTexto, int(262 + t * 26 + sine(t) * 5), int(66 - t * 34), "z", CREAM, a * 0.85f);
    }
  }

  const Rect drawn = canvas.touched;
  Rect dirty = cleaned;
  dirty.add(drawn);
  previous_ = drawn;
  return dirty;
}

// ---------- tablero ----------
void App::drawWeatherIcon(int cx, int cy, Color paper) {
  const int code = weather_.code;
  const Color sun = hex(0xFFC043), moon = hex(0xF6E7B0), cloud = hex(0xFFFFFF), drop = hex(0x8FD3FF);
  const bool clear = code <= 1, partly = code == 2 || code == 1;
  auto star = [&](float x, float y, float r) {
    if (weather_.day) {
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
  static const char* const MONTHS[] = {"enero", "febrero", "marzo", "abril", "mayo", "junio", "julio",
                                       "agosto", "septiembre", "octubre", "noviembre", "diciembre"};
  // Solo se redibuja si cambia algo visible
  Text key;
  key.add(clock_.valid).add(clock_.hour, 2).add(clock_.minute, 2).add(clock_.day, 2).add(clock_.month, 2);
  key.add(clock_.weekday).add(" ").add(int(wifi_)).add(weather_.valid).add(weather_.day).add(" ");
  key.add(weather_.temp).add(" ").add(weather_.max).add(" ").add(weather_.min).add(" ").add(weather_.rain);
  key.add(" ").add(weather_.code);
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
  canvas.fill({0, 0, W, H}, paper);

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
  if (clock_.valid) {
    date.add(DAYS[clock_.weekday % 7]).add(" ").add(clock_.day).add(" de ").add(MONTHS[(clock_.month + 11) % 12]);
  } else {
    date.add(wifi_ == Wifi::SIN_CONFIGURAR ? "Falta configurar el WiFi" : "Buscando la hora...");
  }
  canvas.text(kFontTexto, (W - Lienzo::textWidth(kFontTexto, date.s)) / 2, 140, date.s, ink);

  canvas.roundRect(10, 158, 300, 72, 18, card);
  if (weather_.valid) {
    drawWeatherIcon(50, 193, card);
    Text t;
    t.add(weather_.temp).add("°");
    const int tx = canvas.text(kFontTemp, 90, 211, t.s, CREAM) + 8;
    const char* sky = weatherText(weather_.code);
    const int sx = maxv(tx, 160);
    const bool fits = sx + Lienzo::textWidth(kFontTexto, sky) <= 300;
    canvas.text(fits ? kFontTexto : kFontChica, sx, 189, sky, CREAM);
    Text d;
    d.add(weather_.min).add("° a ").add(weather_.max).add("° · ").add(weather_.rain).add("%");
    const int dx = canvas.text(kFontChica, sx, 214, d.s, CREAM, 0.85f);
    canvas.ellipse(dx + 9, 210, 3.6f, 4.2f, hex(0x8FD3FF));
    canvas.triangle(dx + 5.8f, 208, dx + 12.2f, 208, dx + 9, 201, hex(0x8FD3FF));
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

}  // namespace monito
