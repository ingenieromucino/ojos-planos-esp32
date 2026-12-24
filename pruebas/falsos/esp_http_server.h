// Imitacion minima del servidor de ESP-IDF: atiende de verdad en 127.0.0.1 (PUERTO), de uno en uno.
#pragma once
#include <arpa/inet.h>
#include <strings.h>
#include <sys/socket.h>

#include <vector>

#include "Arduino.h"
#define ESP_FAIL -1
enum httpd_method_t { HTTP_GET, HTTP_POST };
struct httpd_req_t {
  size_t content_len = 0;
  int fd = 0;
  std::string head, rest, status = "200 OK", extra;
};
struct httpd_uri_t {
  const char* uri;
  httpd_method_t method;
  esp_err_t (*handler)(httpd_req_t*);
  void* user_ctx;
};
struct httpd_config_t {
  int stack_size, task_priority, core_id, max_open_sockets;
  bool lru_purge_enable;
};
#define HTTPD_DEFAULT_CONFIG() {}
using httpd_handle_t = std::vector<httpd_uri_t>*;

inline std::string fakeHeader(httpd_req_t* r, const char* name) {
  for (size_t i = r->head.find("\r\n"); i != std::string::npos && i + 2 < r->head.size(); i = r->head.find("\r\n", i + 2)) {
    const size_t colon = r->head.find(':', i + 2), end = r->head.find("\r\n", i + 2);
    if (colon == std::string::npos || end == std::string::npos || colon > end) break;
    if (!strcasecmp(r->head.substr(i + 2, colon - i - 2).c_str(), name)) return r->head.substr(colon + 2, end - colon - 2);
  }
  return "";
}
inline esp_err_t httpd_req_get_hdr_value_str(httpd_req_t* r, const char* name, char* out, size_t n) {
  const std::string v = fakeHeader(r, name);
  if (v.empty() || v.size() >= n) return ESP_FAIL;
  return strcpy(out, v.c_str()), ESP_OK;
}
inline int httpd_req_recv(httpd_req_t* r, char* out, size_t n) {
  if (r->rest.empty()) return ::recv(r->fd, out, n, 0);
  n = std::min(n, r->rest.size());
  memcpy(out, r->rest.data(), n);
  r->rest.erase(0, n);
  return n;
}
inline void httpd_resp_set_status(httpd_req_t* r, const char* s) { r->status = s; }
inline void httpd_resp_set_hdr(httpd_req_t* r, const char* k, const char* v) { r->extra += std::string(k) + ": " + v + "\r\n"; }
inline void httpd_resp_set_type(httpd_req_t* r, const char* t) { httpd_resp_set_hdr(r, "Content-Type", t); }
inline esp_err_t httpd_resp_send(httpd_req_t* r, const char* d, size_t n) {
  std::string out = "HTTP/1.1 " + r->status + "\r\nConnection: close\r\nContent-Length: " + std::to_string(n) + "\r\n" + r->extra + "\r\n";
  out.append(d, n);
  for (size_t i = 0; i < out.size();) {
    const ssize_t k = ::send(r->fd, out.data() + i, out.size() - i, MSG_NOSIGNAL);
    if (k <= 0) return ESP_FAIL;
    i += k;
  }
  return ESP_OK;
}
inline void httpd_register_uri_handler(httpd_handle_t h, const httpd_uri_t* u) { h->push_back(*u); }
inline esp_err_t httpd_start(httpd_handle_t* out, httpd_config_t*) {
  const httpd_handle_t routes = *out = new std::vector<httpd_uri_t>;
  const int s = socket(AF_INET, SOCK_STREAM, 0), on = 1;
  setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &on, sizeof on);
  sockaddr_in a{};
  a.sin_family = AF_INET, a.sin_addr.s_addr = htonl(INADDR_LOOPBACK), a.sin_port = htons(atoi(getenv("PUERTO")));
  if (bind(s, reinterpret_cast<sockaddr*>(&a), sizeof a) || listen(s, 16)) return ESP_FAIL;
  std::thread([=] {
    for (;;) {
      httpd_req_t r;
      r.fd = accept(s, nullptr, nullptr);
      timeval wait{1, 0};
      setsockopt(r.fd, SOL_SOCKET, SO_RCVTIMEO, &wait, sizeof wait);
      size_t end;
      char b[1024];
      while ((end = r.head.find("\r\n\r\n")) == std::string::npos) {
        const ssize_t n = ::recv(r.fd, b, sizeof b, 0);
        if (n <= 0) break;
        r.head.append(b, n);
      }
      if (end != std::string::npos) {
        r.rest = r.head.substr(end + 4), r.head.resize(end + 2);
        r.content_len = atoi(fakeHeader(&r, "Content-Length").c_str());
        bool found = false;
        for (const httpd_uri_t& u : *routes)
          if (!found && !r.head.rfind(std::string(u.method == HTTP_POST ? "POST " : "GET ") + u.uri + " ", 0)) found = true, u.handler(&r);
        if (!found) httpd_resp_set_status(&r, "404 Not Found"), httpd_resp_send(&r, "", 0);
      }
      shutdown(r.fd, SHUT_WR);
      while (::recv(r.fd, b, sizeof b, 0) > 0) {}
      close(r.fd);
    }
  }).detach();
  return ESP_OK;
}
