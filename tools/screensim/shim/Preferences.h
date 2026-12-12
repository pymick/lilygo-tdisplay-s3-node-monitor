#pragma once
#include <Arduino.h>

// No flash on the desktop: nothing is remembered between runs
class Preferences {
 public:
  bool begin(const char*, bool) { return true; }
  void end() {}
  String getString(const char*, const char* def = "") { return String(def); }
  size_t putString(const char*, const String& v) { return v.length(); }
  bool isKey(const char*) { return false; }
  bool remove(const char*) { return true; }
  bool clear() { return true; }
};
