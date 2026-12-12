// Desktop stand-in for the parts of Arduino/ESP32 the UI and model code use.
// Only for tools/screensim -- never compiled into the firmware.
#pragma once
#include <cstdint>
#include <cstddef>
#include <cstdlib>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <cmath>
#include <math.h>
#include <ctime>
#include <time.h>
#include <string>

#define OUTPUT 1
#define INPUT_PULLUP 2
#define HIGH 1
#define LOW 0

extern uint32_t g_simMillis;   // simulated millis()
extern time_t g_simEpoch;      // simulated wall clock (shown as local time)

inline uint32_t millis() { return g_simMillis; }
inline void delay(uint32_t) {}
inline void pinMode(int, int) {}
inline void digitalWrite(int, int) {}
inline int digitalRead(int) { return HIGH; }
inline void ledcSetup(int, int, int) {}
inline void ledcAttachPin(int, int) {}
inline void ledcWrite(int, int) {}
inline bool psramFound() { return true; }
inline void* ps_malloc(size_t n) { return malloc(n); }
inline long random(long n) { return n > 0 ? rand() % n : 0; }   // Arduino: random(max)

inline size_t strlcpy(char* dst, const char* src, size_t n) {
  const size_t len = strlen(src);
  if (n) {
    const size_t c = len < n - 1 ? len : n - 1;
    memcpy(dst, src, c);
    dst[c] = '\0';
  }
  return len;
}

// Fixed clock: time() returns g_simEpoch, localtime_r() treats it as local time
inline time_t sim_time(time_t* t) {
  if (t) *t = g_simEpoch;
  return g_simEpoch;
}
inline struct tm* sim_localtime_r(const time_t* t, struct tm* out) {
  gmtime_s(out, t);
  return out;
}
#define time(x) sim_time(x)
#define localtime_r sim_localtime_r

struct SimSerial {
  void printf(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
  }
};
extern SimSerial Serial;

class String {
 public:
  String() {}
  String(const char* s) : s_(s ? s : "") {}
  String& operator+=(const char* s) { s_ += s; return *this; }
  String& operator+=(char c) { s_ += c; return *this; }
  bool operator==(const String& o) const { return s_ == o.s_; }
  unsigned length() const { return (unsigned)s_.size(); }
  int indexOf(char c, unsigned from = 0) const {
    const size_t p = s_.find(c, from);
    return p == std::string::npos ? -1 : (int)p;
  }
  String substring(unsigned a, unsigned b) const { return String(s_.substr(a, b - a).c_str()); }
  const char* c_str() const { return s_.c_str(); }

 private:
  std::string s_;
};
