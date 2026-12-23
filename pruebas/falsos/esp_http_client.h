#pragma once
#include "Arduino.h"
// Responde con el archivo indicado en CLIMA (una respuesta de Open-Meteo).
struct esp_http_client_config_t {
  const char* url;
  int timeout_ms;
  esp_err_t (*crt_bundle_attach)(void*);
};
using esp_http_client_handle_t = FILE*;
inline FILE* esp_http_client_init(esp_http_client_config_t*) { return fopen(getenv("CLIMA"), "r"); }
inline int esp_http_client_open(FILE*, int) { return ESP_OK; }
inline int esp_http_client_fetch_headers(FILE*) { return 0; }
inline int esp_http_client_get_status_code(FILE*) { return 200; }
inline int esp_http_client_read(FILE* f, char* b, int n) { return fread(b, 1, n, f); }
inline int esp_http_client_cleanup(FILE* f) { return fclose(f); }
