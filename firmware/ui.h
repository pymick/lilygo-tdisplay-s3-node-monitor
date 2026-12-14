// Screens: boot/orientation check, overview, per-node detail, alert, OTA,
// menu and settings-page code, setup hotspot.
// Every frame is drawn into one full-screen sprite in PSRAM and pushed to the
// LCD in one go, so there is no flicker.
#pragma once
#include <Arduino.h>
#include "buttons.h"

namespace ui {
void begin();                              // power, LCD init, backlight, sprite
void handle(Btn e);                        // button event from buttons::poll()
void openMenu();                           // upper button held: settings page / hotspot
void loop();                               // redraw when something changed
void redrawNow();                          // draw right away (before something that blocks)
void otaScreen(int pct, const char* msg,  // pct < 0 = error
               const char* cmd = "ota --flash firmware.bin");
}
