// Settings page in your normal network, for a phone or a computer.
//
// Closed by default: no web server runs. Picking "Settings" in the display's
// menu (hold the upper button for SETUP_HOLD_MS) opens it for
// SETTINGS_OPEN_MS and shows a QR code with its address. The address carries
// a random key, made new each time the page is opened from closed; the page
// only answers requests with that key. So a change needs someone who has seen
// the display, with no password to remember. A USB cable counts as being at
// the display too: the browser installer's "Visit device" opens it (improv.*).
//
// Saving restarts the display to apply the settings (cfg never changes while
// running). The page stays open across that restart, with the same key. So
// does a firmware update started from the page (fwupdate.*).
//
// Wi-Fi itself is not on this page: a wrong value there would cut the page
// off. That is what the setup hotspot (portal.*) is for.
#pragma once
#include <Arduino.h>

namespace webcfg {
void begin();               // after cfg_store::begin(): reopens the page after a Save restart
void loop();                // call every loop()
void unlock();              // menu: open the page (or extend it) for SETTINGS_OPEN_MS
void lock();                // close now (also: the setup hotspot needs port 80)
void restartKeepingPage();  // restart; the page (if open) stays open with the same key
bool isOpen();
uint32_t openForMs();       // time left, 0 = closed
const char* address();      // "192.168.1.50/?k=K7PX2M", "" while not on Wi-Fi

int qrSize();               // QR code of the address, width in modules (0 = none)
bool qrModule(int x, int y);
}
