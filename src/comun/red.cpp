#include "red.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <WiFi.h>
#include <esp_http_client.h>
#include <esp_wifi.h>
#include <improv.h>

#include <atomic>
#include <string>
#include <vector>

// Certificados raiz de Mozilla que trae ESP-IDF. Se declara a mano porque el
// encabezado con ese nombre en Arduino es de otra copia que viene vacia.
extern "C" esp_err_t esp_crt_bundle_attach(void* conf);

namespace red {

static const char* const TZ_MEXICO = "CST6";  // America/Mexico_City: UTC-6 todo el año
static const char* const WEATHER_URL =
    "https://api.open-meteo.com/v1/forecast?latitude=20.7236&longitude=-103.3848"
    "&current=temperature_2m,weather_code,is_day"
    "&daily=temperature_2m_max,temperature_2m_min,precipitation_probability_max,weather_code"
    "&timezone=America%2FMexico_City&forecast_days=2";
constexpr uint32_t WEATHER_EVERY = 15 * 60 * 1000, WEATHER_RETRY = 60 * 1000;
constexpr uint32_t WEATHER_EXPIRES = 3 * 60 * 60 * 1000;
constexpr uint32_t CONNECT_TIMEOUT = 15000, RECONNECT_EVERY = 30000, SCAN_TIMEOUT = 12000;

static std::atomic<monito::Wifi> state{monito::Wifi::SIN_CONFIGURAR};
static portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
static monito::Weather lastWeather;
static uint32_t weatherAt = 0;

// ---------- WiFi: solo lo toca networkTask ----------
struct Credentials {
  std::string ssid, pass;
};
static Credentials saved, candidate;
static bool connecting = false, provisioning = false, scanning = false;
static uint32_t connectStart = 0, lastAttempt = 0, scanStart = 0, improvAt = 0;

static void loadCredentials() {
  Preferences p;
  if (!p.begin("monito", true)) return;
  saved.ssid = p.getString("ssid", "").c_str();
  saved.pass = p.getString("pass", "").c_str();
  p.end();
}

static bool saveCredentials(const Credentials& c) {
  Preferences p;
  if (!p.begin("monito", false)) return false;
  bool ok = p.putString("ssid", c.ssid.c_str()) == c.ssid.size();
  ok &= p.putString("pass", c.pass.c_str()) == c.pass.size();
  p.end();
  return ok;
}

static void connectTo(const Credentials& c) {
  candidate = c;
  WiFi.disconnect();
  WiFi.begin(c.ssid.c_str(), c.pass.empty() ? nullptr : c.pass.c_str());
  connecting = true;
  connectStart = lastAttempt = millis();
  state = monito::Wifi::CONECTANDO;
}

// ---------- Improv Serial ----------
static void sendPacket(improv::ImprovSerialType type, const std::vector<uint8_t>& data) {
  std::vector<uint8_t> out = {'I', 'M', 'P', 'R', 'O', 'V', improv::IMPROV_SERIAL_VERSION, type, uint8_t(data.size())};
  out.insert(out.end(), data.begin(), data.end());
  uint8_t sum = 0;
  for (uint8_t b : out) sum += b;
  out.push_back(sum);
  out.push_back('\n');
  Serial.write(out.data(), out.size());
}
static void sendState(improv::State s) { sendPacket(improv::TYPE_CURRENT_STATE, {s}); }
static void sendError(improv::Error e) { sendPacket(improv::TYPE_ERROR_STATE, {e}); }
static void sendResponse(improv::Command c, const std::vector<std::string>& values) {
  sendPacket(improv::TYPE_RPC_RESPONSE, improv::build_rpc_response(c, values, false));
}

static improv::State improvState() {
  if (provisioning) return improv::STATE_PROVISIONING;
  return WiFi.status() == WL_CONNECTED ? improv::STATE_PROVISIONED : improv::STATE_AUTHORIZED;
}

static bool onCommand(const improv::ImprovCommand& cmd) {
  improvAt = millis();
  switch (cmd.command) {
    case improv::GET_CURRENT_STATE: {
      const improv::State s = improvState();
      sendState(s);
      if (s == improv::STATE_PROVISIONED) sendResponse(improv::GET_CURRENT_STATE, {});
      break;
    }
    case improv::GET_DEVICE_INFO:
      sendResponse(improv::GET_DEVICE_INFO, {monito::ROUND ? "Monito redondo" : "Monito", FW_VERSION, "ESP32-S3", "Monito de escritorio"});
      break;
    case improv::GET_WIFI_NETWORKS:
      if (scanning || provisioning) break;  // la respuesta en curso sirve para ambas
      if (connecting) {                     // no se puede buscar redes mientras conecta
        connecting = false;
        WiFi.disconnect();
      }
      WiFi.scanDelete();
      WiFi.scanNetworks(true);
      scanning = true;
      scanStart = millis();
      break;
    case improv::WIFI_SETTINGS:
      if (cmd.ssid.empty() || cmd.ssid.size() > 32 || cmd.password.size() > 64) {
        sendError(improv::ERROR_INVALID_RPC);
        break;
      }
      if (scanning) {
        esp_wifi_scan_stop();
        WiFi.scanDelete();
        scanning = false;
      }
      sendError(improv::ERROR_NONE);
      provisioning = true;
      sendState(improv::STATE_PROVISIONING);
      connectTo({cmd.ssid, cmd.password});
      break;
    default:
      sendError(improv::ERROR_UNKNOWN_RPC);
  }
  return true;
}

static void readImprov() {
  static uint8_t buffer[300];
  static size_t position = 0;
  static uint32_t lastByte = 0;
  if (position && millis() - lastByte > 500) position = 0;  // paquete a medias
  while (Serial.available()) {
    const uint8_t b = Serial.read();
    lastByte = millis();
    buffer[position] = b;
    const bool more = improv::parse_improv_serial_byte(position, b, buffer, onCommand, sendError);
    // El ultimo byte (checksum) termina el paquete aunque el comando haya sido valido
    const bool done = position >= 9 && position == size_t(9 + buffer[8]);
    if (more && !done) {
      position++;
    } else {
      position = 0;
      if (!done && b == 'I') buffer[position++] = b;
    }
  }
}

static void checkScan() {
  if (!scanning) return;
  const int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_RUNNING && millis() - scanStart < SCAN_TIMEOUT) return;
  scanning = false;
  std::vector<String> seen;
  for (int i = 0; i < n; i++) {  // vienen ordenadas de mejor a peor señal
    const String ssid = WiFi.SSID(i);
    bool repeated = ssid.isEmpty();
    for (const String& s : seen) repeated |= s == ssid;
    if (repeated) continue;
    seen.push_back(ssid);
    sendResponse(improv::GET_WIFI_NETWORKS, {ssid.c_str(), std::to_string(WiFi.RSSI(i)),
                                             WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? "NO" : "YES"});
  }
  sendResponse(improv::GET_WIFI_NETWORKS, {});  // lista vacia = fin
  WiFi.scanDelete();
}

static void checkConnection() {
  const uint32_t now = millis();
  const bool online = WiFi.status() == WL_CONNECTED;
  if (connecting) {
    // Pequeña espera para no leer el estado de la conexion anterior
    if (online && now - connectStart > 1000) {
      connecting = false;
      state = monito::Wifi::CONECTADO;
      if (provisioning) {
        provisioning = false;
        saved = candidate;  // se guarda solo si la contraseña funciono
        if (!saveCredentials(saved)) Serial.println("No se pudo guardar el WiFi");
        sendState(improv::STATE_PROVISIONED);
        sendResponse(improv::WIFI_SETTINGS, {});
      }
    } else if (now - connectStart > CONNECT_TIMEOUT) {
      connecting = false;
      WiFi.disconnect();
      if (provisioning) {
        provisioning = false;
        sendError(improv::ERROR_UNABLE_TO_CONNECT);
        sendState(improv::STATE_AUTHORIZED);
      }
    }
    return;
  }
  if (online) {
    state = monito::Wifi::CONECTADO;
    return;
  }
  state = saved.ssid.empty() ? monito::Wifi::SIN_CONFIGURAR : monito::Wifi::SIN_SENAL;
  // No estorbar mientras alguien esta configurando desde la pagina
  const bool busy = scanning || (improvAt && now - improvAt < 10000);
  if (!saved.ssid.empty() && !busy && now - lastAttempt > RECONNECT_EVERY) connectTo(saved);
}

static void networkTask(void*) {
  WiFi.persistent(false);  // la contraseña vive solo en nuestra NVS
  WiFi.setAutoReconnect(false);
  WiFi.mode(WIFI_STA);
  if (!saved.ssid.empty()) connectTo(saved);
  for (;;) {
    readImprov();
    checkScan();
    checkConnection();
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}

// ---------- clima ----------
static bool fetchWeather() {
  esp_http_client_config_t config = {};
  config.url = WEATHER_URL;
  config.timeout_ms = 10000;
  config.crt_bundle_attach = esp_crt_bundle_attach;  // valida el certificado HTTPS
  esp_http_client_handle_t http = esp_http_client_init(&config);
  if (!http) return false;
  std::string body;
  if (esp_http_client_open(http, 0) == ESP_OK) {
    esp_http_client_fetch_headers(http);
    char chunk[256];
    int n;
    if (esp_http_client_get_status_code(http) == 200)
      while (body.size() < 8192 && (n = esp_http_client_read(http, chunk, sizeof chunk)) > 0) body.append(chunk, n);
  }
  esp_http_client_cleanup(http);

  JsonDocument doc;
  if (body.empty() || deserializeJson(doc, body)) return false;
  const JsonObject now = doc["current"];
  const JsonObject daily = doc["daily"];
  if (!now["temperature_2m"].is<float>() || !daily["temperature_2m_max"][0].is<float>() ||
      !daily["temperature_2m_min"][0].is<float>())
    return false;
  monito::Weather w;
  w.valid = true;
  w.temp = lroundf(now["temperature_2m"].as<float>());
  w.code = now["weather_code"] | -1;
  w.day = (now["is_day"] | 1) != 0;
  w.max = lroundf(daily["temperature_2m_max"][0].as<float>());
  w.min = lroundf(daily["temperature_2m_min"][0].as<float>());
  w.rain = daily["precipitation_probability_max"][0] | 0;
  if (daily["temperature_2m_max"][1].is<float>() && daily["temperature_2m_min"][1].is<float>()) {
    w.hasTomorrow = true;
    w.tomorrowMax = lroundf(daily["temperature_2m_max"][1].as<float>());
    w.tomorrowMin = lroundf(daily["temperature_2m_min"][1].as<float>());
    w.tomorrowRain = daily["precipitation_probability_max"][1] | 0;
    w.tomorrowCode = daily["weather_code"][1] | -1;
  }
  portENTER_CRITICAL(&lock);
  lastWeather = w;
  weatherAt = millis();
  portEXIT_CRITICAL(&lock);
  return true;
}

static void weatherTask(void*) {
  for (;;) {
    while (state != monito::Wifi::CONECTADO) vTaskDelay(pdMS_TO_TICKS(500));
    vTaskDelay(pdMS_TO_TICKS(fetchWeather() ? WEATHER_EVERY : WEATHER_RETRY));
  }
}

// ---------- lo que lee la pantalla ----------
void begin() {
  loadCredentials();
  if (!saved.ssid.empty()) state = monito::Wifi::CONECTANDO;
  configTzTime(TZ_MEXICO, "pool.ntp.org", "time.google.com");
  xTaskCreatePinnedToCore(networkTask, "red", 8192, nullptr, 2, nullptr, 0);
  xTaskCreatePinnedToCore(weatherTask, "clima", 10240, nullptr, 1, nullptr, 0);
}

monito::Wifi wifi() { return state; }

monito::Clock clock() {
  monito::Clock c;
  const time_t now = time(nullptr);
  struct tm t;
  localtime_r(&now, &t);
  c.valid = t.tm_year >= 124;  // antes de 2024 = todavia no llega la hora de internet
  c.hour = t.tm_hour;
  c.minute = t.tm_min;
  c.weekday = t.tm_wday;
  c.day = t.tm_mday;
  c.month = t.tm_mon + 1;
  c.year = t.tm_year + 1900;
  return c;
}

monito::Weather weather() {
  portENTER_CRITICAL(&lock);
  monito::Weather w = lastWeather;
  const uint32_t at = weatherAt;
  portEXIT_CRITICAL(&lock);
  if (millis() - at > WEATHER_EXPIRES) w.valid = false;  // mejor nada que un clima viejo
  return w;
}

}  // namespace red
