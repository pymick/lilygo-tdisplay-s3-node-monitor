#pragma once
#include <Arduino.h>

struct SimIP {
  String toString() const { return String("192.168.20.50"); }
};
struct SimWiFi {
  SimIP localIP() const { return SimIP(); }
};
extern SimWiFi WiFi;
