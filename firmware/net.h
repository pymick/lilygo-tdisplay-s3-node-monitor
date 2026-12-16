// Wi-Fi connection management, NTP and ArduinoOTA (own builds only, ENABLE_ARDUINO_OTA).
#pragma once
#include <Arduino.h>

namespace net {
void begin();               // start connecting (returns immediately)
void loop();                // call every loop(): reconnect watchdog + OTA
bool connected();           // safe to call from any task
bool everConnected();
uint32_t disconnectedForMs();
bool otaActive();
}
