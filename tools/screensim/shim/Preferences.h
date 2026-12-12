#pragma once
#include <Arduino.h>

// No flash on the desktop: nothing is remembered between runs
class Preferences {
 public:
  bool begin(const char*, bool) { return true; }
  void end() {}
  String getString(const char*, const char* def) { return String(def); }
  size_t putString(const char*, const String& v) { return v.length(); }
};
