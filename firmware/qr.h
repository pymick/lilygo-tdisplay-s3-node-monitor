// QR codes for the display, made with ESP-IDF's generator (part of the esp32
// core). Used by the setup hotspot and the settings page.
#pragma once
#include <Arduino.h>

struct QrCode {
  static const int MAX = 41;   // up to version 6: about 100 characters
  uint8_t m[MAX * MAX];
  int n = 0;                   // width in modules, 0 = none

  bool make(const char* text); // false if it did not fit (n = 0)
  bool module(int x, int y) const { return x >= 0 && y >= 0 && x < n && y < n && m[y * n + x]; }
};
