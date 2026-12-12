// Setup hotspot ("captive portal") for the first setup and for moving to a
// new network. Uses WiFiManager (github.com/tzapu/WiFiManager).
//
// The display opens its own Wi-Fi network and shows a QR code. Scanning it
// with a phone joins that network, and the phone opens the setup page by
// itself: pick your Wi-Fi, enter the Prometheus address and time zone,
// save. The values are stored in the settings (cfg) and the display restarts.
//
// Opens automatically when no Wi-Fi is set up. Otherwise: hold the upper
// button for SETUP_HOLD_MS, or type "wifi-setup" in the serial console.
#pragma once
#include <Arduino.h>

namespace portal {
void start(bool withTimeout);   // open the hotspot; withTimeout: close after a while if unused
void loop();                    // call every loop() while active()
bool active();
bool saved();                   // settings saved, restarting in a moment
const char* apName();           // e.g. "HomelabDisplay-1A2B"
uint32_t closesInMs();          // 0 = stays open until setup is done

int qrSize();                   // QR code width in modules (0 = none)
bool qrModule(int x, int y);    // true = dark module
}
