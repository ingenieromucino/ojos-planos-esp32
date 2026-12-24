// WiFi imaginario: "Casa" con clave "secreta123" conecta; lo demas falla.
#pragma once
#include "Arduino.h"
enum { WL_DISCONNECTED = 6, WL_CONNECTED = 3 };
enum { WIFI_STA, WIFI_AUTH_OPEN = 0, WIFI_AUTH_WPA2 = 3, WIFI_SCAN_RUNNING = -1 };
struct FakeIP {
  String toString() { return "127.0.0.1"; }
};
struct FakeWiFi {
  FakeIP localIP() { return {}; }
  uint32_t onlineAt = 0, scanAt = 0;
  void persistent(bool) {}
  void setAutoReconnect(bool) {}
  void mode(int) {}
  void disconnect() { onlineAt = 0; }
  void begin(const char* s, const char* p) {
    onlineAt = std::string(s) == "Casa" && p && std::string(p) == "secreta123" ? millis() + 1200 : 0;
  }
  int status() { return onlineAt && millis() > onlineAt ? WL_CONNECTED : WL_DISCONNECTED; }
  void scanDelete() {}
  void scanNetworks(bool) { scanAt = millis(); }
  int scanComplete() { return millis() - scanAt > 800 ? 4 : WIFI_SCAN_RUNNING; }
  String SSID(int i) { return String((const char*[]){"Casa", "Cafetería ñ", "Casa", ""}[i]); }
  int RSSI(int i) { return -40 - i * 10; }
  int encryptionType(int i) { return i == 1 ? WIFI_AUTH_OPEN : WIFI_AUTH_WPA2; }
};
inline FakeWiFi WiFi;
