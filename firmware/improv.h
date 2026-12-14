// Improv Serial (improv-wifi.com/serial): set up Wi-Fi over the USB cable.
//
// The browser installer (ESP Web Tools) speaks it: right after installing,
// it asks for the Wi-Fi network and password and sends them over USB. The
// display joins, saves them, and answers with the address of its settings
// page, which the installer offers as a button. So a first setup at a
// computer needs no phone and no hotspot.
//
// Being plugged in by USB counts like a press on the display's button: the
// answer opens the settings page for SETTINGS_OPEN_MS (see webcfg.h).
//
// Improv packets share the USB serial port with the settings console: they
// start with "IMPROV", which no console command does.
#pragma once
#include <Arduino.h>

namespace improv {
// Feed one received byte. Returns how many bytes the console should handle
// (written to `pass`, at most 7): 0 while the byte belongs to an Improv packet.
size_t feed(uint8_t c, uint8_t* pass);
void loop();    // call every loop(): finishes a Wi-Fi attempt or a scan
bool busy();    // joining a Wi-Fi network: the Wi-Fi watchdog waits
}
