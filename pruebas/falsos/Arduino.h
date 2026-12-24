// Imitacion minima de Arduino para correr src/red.cpp en la computadora.
// Serial son stdin/stdout, asi el SDK real de Improv puede hablar con el.
#pragma once
#include <fcntl.h>
#include <math.h>
#include <poll.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include <chrono>
#include <cstdint>
#include <map>
#include <string>
#include <thread>

class String : public std::string {
 public:
  using std::string::string;
  String(const std::string& s) : std::string(s) {}
  bool isEmpty() const { return empty(); }
};
inline uint32_t millis() {
  static const auto t0 = std::chrono::steady_clock::now();
  return 1 + std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
}
struct FakeSerial {
  int available() {
    pollfd p{0, POLLIN, 0};
    if (poll(&p, 1, 0) <= 0) return 0;
    if (!(p.revents & POLLIN)) _exit(0);
    return 1;
  }
  int read() {
    uint8_t b;
    if (::read(0, &b, 1) != 1) _exit(0);
    return b;
  }
  void write(const uint8_t* d, size_t n) { (void)!::write(1, d, n); }
  void println(const char* s) { dprintf(1, "%s\n", s); }
};
inline FakeSerial Serial;

using portMUX_TYPE = int;
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(m) (void)(m)
#define portEXIT_CRITICAL(m) (void)(m)
#define pdMS_TO_TICKS(x) (x)
uint32_t esp_random();
inline void vTaskDelay(uint32_t ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
inline void xTaskCreatePinnedToCore(void (*f)(void*), const char*, int, void* a, int, void*, int) {
  std::thread(f, a).detach();
}
inline void configTzTime(const char* tz, const char*, const char*) { setenv("TZ", tz, 1), tzset(); }
using esp_err_t = int;
#define ESP_OK 0
