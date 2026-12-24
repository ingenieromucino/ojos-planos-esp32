#include "celular.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <WiFi.h>
#include <esp_http_server.h>

#include <mutex>
#include <string>

#include "nombre.h"

// src/comun/celular.html, dentro del programa
extern const uint8_t PAGE[] asm("_binary_src_comun_celular_html_start");
extern const uint8_t PAGE_END[] asm("_binary_src_comun_celular_html_end");

namespace celular {

constexpr size_t KEY_LETTERS = 12, MAX_BODY = 1024;

// El servidor corre en su propia tarea. Aqui se dejan las ordenes y loop(), el unico que
// toca al monito, las recoge y publica como quedo.
static std::mutex guard;
static std::string key, order, state;
static bool waiting = false, arrived = false;
static uint32_t applied = 0;

// ---------- servidor ----------
static bool allowed(httpd_req_t* req) {
  char given[KEY_LETTERS + 2] = {};
  if (httpd_req_get_hdr_value_str(req, "X-Clave", given, sizeof given) != ESP_OK) return false;
  std::lock_guard<std::mutex> hold(guard);
  if (key.size() != KEY_LETTERS || strlen(given) != KEY_LETTERS) return false;
  uint8_t diff = 0;  // compara todo siempre, para no dar pistas con el tiempo
  for (size_t i = 0; i < KEY_LETTERS; i++) diff |= uint8_t(given[i]) ^ uint8_t(key[i]);
  return diff == 0;
}

static esp_err_t fail(httpd_req_t* req, const char* status, bool hangUp = false) {
  httpd_resp_set_status(req, status);
  httpd_resp_send(req, "", 0);
  return hangUp ? ESP_FAIL : ESP_OK;
}

static esp_err_t sendState(httpd_req_t* req) {
  std::string out;
  {
    std::lock_guard<std::mutex> hold(guard);
    out = state;
  }
  httpd_resp_set_type(req, "application/json");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  return httpd_resp_send(req, out.c_str(), out.size());
}

static esp_err_t onPage(httpd_req_t* req) {
  httpd_resp_set_type(req, "text/html; charset=utf-8");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  httpd_resp_set_hdr(req, "Referrer-Policy", "no-referrer");
  httpd_resp_set_hdr(req, "Content-Security-Policy",
                     "default-src 'none'; img-src data:; style-src 'unsafe-inline'; script-src 'unsafe-inline'; "
                     "connect-src 'self'; form-action 'none'; base-uri 'none'; frame-ancestors 'none'");
  return httpd_resp_send(req, reinterpret_cast<const char*>(PAGE), PAGE_END - PAGE);
}

static esp_err_t onRead(httpd_req_t* req) {
  if (!allowed(req)) return fail(req, "403 Forbidden");
  {
    std::lock_guard<std::mutex> hold(guard);
    arrived = true;
  }
  return sendState(req);
}

static esp_err_t onOrder(httpd_req_t* req) {
  if (!allowed(req)) return fail(req, "403 Forbidden");
  if (!req->content_len || req->content_len > MAX_BODY) return fail(req, "413 Payload Too Large", true);
  std::string body(req->content_len, 0);
  for (size_t n = 0; n < body.size();) {
    const int got = httpd_req_recv(req, &body[n], body.size() - n);
    if (got <= 0) return fail(req, "408 Request Timeout", true);
    n += got;
  }
  JsonDocument doc;
  if (deserializeJson(doc, body) || !doc.is<JsonObject>()) return fail(req, "400 Bad Request");

  uint32_t turn;
  {
    std::lock_guard<std::mutex> hold(guard);
    order = body;
    waiting = true;
    turn = applied;
  }
  for (int i = 0; i < 100; i++) {  // el servidor atiende de uno en uno: no se encima otra orden
    vTaskDelay(pdMS_TO_TICKS(20));
    bool done;
    {
      std::lock_guard<std::mutex> hold(guard);
      done = applied != turn;
    }
    if (done) return sendState(req);
  }
  return fail(req, "503 Service Unavailable");
}

static bool startServer() {
  httpd_handle_t server = nullptr;
  httpd_config_t config = HTTPD_DEFAULT_CONFIG();
  config.stack_size = 8192;
  config.task_priority = 1;
  config.core_id = 0;  // la animacion corre en el otro nucleo
  config.max_open_sockets = 4;
  config.lru_purge_enable = true;
  if (httpd_start(&server, &config) != ESP_OK) return false;
  auto route = [&](const char* uri, httpd_method_t method, esp_err_t (*handler)(httpd_req_t*)) {
    httpd_uri_t r = {};
    r.uri = uri, r.method = method, r.handler = handler;
    httpd_register_uri_handler(server, &r);
  };
  route("/", HTTP_GET, onPage);
  route("/api", HTTP_GET, onRead);
  route("/api", HTTP_POST, onOrder);
  return true;
}

// ---------- clave ----------
static void newKey() {
  std::string k;
  for (size_t i = 0; i < KEY_LETTERS; i++) k += "abcdefghijkmnpqrstuvwxyz23456789"[esp_random() & 31];
  Preferences p;
  if (p.begin("monito", false)) p.putString("clave", k.c_str()), p.end();
  std::lock_guard<std::mutex> hold(guard);
  key = k;
}

static void loadKey() {
  Preferences p;
  std::string k;
  if (p.begin("monito", true)) k = p.getString("clave", "").c_str(), p.end();
  if (k.size() != KEY_LETTERS) return newKey();
  std::lock_guard<std::mutex> hold(guard);
  key = k;
}

// ---------- ordenes, ya en loop() ----------
static void obey(monito::App& app, const std::string& text) {
  JsonDocument doc;
  if (deserializeJson(doc, text)) return;
  monito::Settings s = app.settings();
  auto number = [&](const char* name, int limit, uint8_t& out) {
    const int v = doc[name] | -1;
    if (v >= 0 && v < limit) out = uint8_t(v);
  };
  auto date = [&](const char* name, monito::Date& out) {
    if (!doc[name].is<JsonArray>()) return;
    const int m = doc[name][0] | 0, d = doc[name][1] | 0;
    out = monito::Date();  // una fecha que no existe la descarta setSettings
    if (m > 0 && m < 13 && d > 0 && d < 32) out = {uint8_t(m), uint8_t(d)};
  };
  number("ojos", monito::EYE_COLORS, s.eyes);
  number("disfraz", int(monito::Costume::COUNT) + 1, s.costume);
  const int every = doc["recordar"] | -1;
  if (every == 0 || every == 30 || every == 60 || every == 90) s.reminders = uint8_t(every);
  date("cumple", s.birthday);
  date("cuenta", s.event);
  if (memcmp(&s, &app.settings(), sizeof s)) app.setSettings(s);

  if (doc["nombre"].is<const char*>()) {
    char name[monito::NAME_BYTES];
    monito::cleanText(doc["nombre"], name, monito::NAME_LETTERS);
    if (strcmp(name, app.name()) && nombre::guardar(name)) app.setName(name, false);
  }
  const int screen = doc["pantalla"] | -1;
  if (screen >= 0 && screen < monito::SCREENS) app.setScreen(monito::Screen(screen));
  const int emotion = doc["emocion"] | -1;
  if (emotion >= 0 && emotion < monito::EMOTION_COUNT) app.show(monito::Emotion(emotion));
  if (doc["concentrar"].is<bool>()) {
    app.focus(doc["concentrar"]);
    app.setScreen(app.phase() == monito::Phase::LISTO ? monito::CARA : monito::POMODORO);
  }
  if (doc["mensaje"].is<const char*>()) app.message(doc["mensaje"]);
}

static void publish(const monito::App& app) {
  const monito::Settings& s = app.settings();
  JsonDocument doc;
  doc["nombre"] = app.name();
  doc["pantalla"] = int(app.screen());
  doc["ojos"] = s.eyes;
  doc["disfraz"] = s.costume;
  doc["recordar"] = s.reminders;
  doc["cumple"][0] = s.birthday.month, doc["cumple"][1] = s.birthday.day;
  doc["cuenta"][0] = s.event.month, doc["cuenta"][1] = s.event.day;
  doc["fase"] = int(app.phase());
  doc["faltan"] = app.focusLeft();
  doc["pila"] = app.battery();
  std::string out;
  serializeJson(doc, out);
  std::lock_guard<std::mutex> hold(guard);
  state = out;
}

void step(monito::App& app, uint32_t ms) {
  static uint32_t next = 0, retry = 0;
  static bool running = false;
  std::string text;
  bool order_ = false, hello = false;
  {
    std::lock_guard<std::mutex> hold(guard);
    if (waiting) order_ = true, text.swap(order), waiting = false;
    if (arrived) hello = true, arrived = false;
  }
  if (order_) {
    obey(app, text);
    publish(app);
    std::lock_guard<std::mutex> hold(guard);
    applied++;
  }
  // Ya abrieron la pagina: el codigo sobra y el monito los recibe contento
  if (hello && app.screen() == monito::CELULAR) app.show(monito::FELIZ);

  const bool rekey = app.takeRekey();
  if (rekey) newKey();
  if (!rekey && int32_t(ms - next) < 0) return;
  next = ms + 500;
  publish(app);
  if (WiFi.status() != WL_CONNECTED) return app.setLink("");
  if (!running && int32_t(ms - retry) >= 0) {
    retry = ms + 30000;
    loadKey();  // con el WiFi prendido el azar de la placa es de verdad
    running = startServer();
  }
  if (!running) return;
  const std::string link = std::string("http://") + WiFi.localIP().toString().c_str() + "/#" + key;
  app.setLink(link.c_str());
}

}  // namespace celular
