// =============================================================================
//  Homelab status display
//  LilyGO T-Display-S3 (ESP32-S3, 1.9" ST7789 320x170, 8-bit parallel)
//
//  Pulls node_exporter metrics from Prometheus and shows them on the LCD.
//  Configuration: on the device (phone: hold the upper button for 5 s; or the
//  serial console, "help"), or build-time defaults in user_config.h (copy
//  user_config.example.h).
//
//  Structure
//    settings.h      user_config.h + defaults, board pins
//    cfg.*           runtime settings (NVS, else settings.h defaults)
//    console.*       serial commands to change the settings
//    net.*           Wi-Fi (auto-reconnect), NTP, ArduinoOTA (own builds only)
//    prometheus.*    PromQL queries, node discovery, TCP fallback (own task, core 0)
//    model.*         per-node data shared between the task and the UI
//    ui.*            screens, drawn into a PSRAM sprite (loop task, core 1)
//    buttons.*       debounced short / long press
//    portal.*        setup hotspot with QR code (WiFiManager)
//    webcfg.*        settings page in your network, opened from the menu
//    improv.*        Wi-Fi setup over USB from the browser installer (Improv Serial)
//    fwupdate.*      firmware updates from GitHub, started from the settings page
//    qr.*            QR codes for the screens above
//    night_savers.h  the night animations
//    update_roots.h  certificates for the update download (scripts/make_roots.py)
//
//  The loop below never blocks: all network I/O happens in the background
//  task, so the buttons stay responsive even while Prometheus times out.
// =============================================================================
#include <Arduino.h>
#include <esp_arduino_version.h>
#include <esp_heap_caps.h>
#include "settings.h"
#include "cfg.h"
#include "console.h"
#include "model.h"
#include "net.h"
#include "prometheus.h"
#include "buttons.h"
#include "ui.h"
#include "portal.h"
#include "webcfg.h"
#include "improv.h"
#include "fwupdate.h"

#if ESP_ARDUINO_VERSION_MAJOR >= 3
#error "Use the esp32 core 2.0.14 (LilyGO's tested version; TFT_eSPI does not work on 3.x)"
#endif

// Internal RAM (Wi-Fi, TLS, web server) and the largest Prometheus answer,
// at start and then hourly. Falling numbers over days mean a leak or
// fragmentation. The settings page shows the same.
void logHeap() {
  LOGF("[heap] up %lu h: internal %u KB free, largest block %u KB, lowest %u KB; "
       "largest Prometheus answer %lu B\n",
       (unsigned long)(millis() / 3600000UL), (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024),
       (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL) / 1024),
       (unsigned)(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL) / 1024),
       (unsigned long)prom::largestResponse());
}

void setup() {
  Serial.begin(115200);
#if ARDUINO_USB_CDC_ON_BOOT && ARDUINO_USB_MODE
  // Never wait for a USB host to read the log (e.g. powered from a server's
  // USB port with no serial monitor open): drop output instead of blocking.
  Serial.setTxTimeoutMs(0);
#endif
  LOGF("\n[boot] homelab display v%s\n", FW_VERSION);

  cfg_store::begin();   // settings: saved on the device, else build defaults
  fwupdate::begin();    // just updated? then this firmware still has to prove itself
  webcfg::begin();      // settings page: still open if a Save restarted us
  model::begin();
  ui::begin();          // shows the boot / orientation screen
  buttons::begin();
  net::begin();         // non-blocking: connects in the background
  prom::begin();        // starts polling once Wi-Fi is up
  logHeap();
}

void loop() {
  net::loop();                  // reconnect watchdog, OTA
  console::loop();              // settings commands and Improv packets over USB
  improv::loop();               // Wi-Fi set over USB: finish joining / scanning
  webcfg::loop();               // settings page, while it is open
  fwupdate::loop();             // confirm a new firmware; install one the page asked for
  ui::handle(buttons::poll());  // button events

  // Upper button held: the menu (settings page, hotspot). Once per hold.
  static bool holdUsed = false;
  const uint32_t held = buttons::upperHeldMs();
  if (!held) holdUsed = false;
  else if (!holdUsed && held >= SETUP_HOLD_MS) {
    holdUsed = true;
    ui::openMenu();
  }
  ui::loop();                   // redraw if needed

  static uint32_t heapAt = millis();  // hourly heap line in the log
  if (millis() - heapAt >= 3600000UL) {
    heapAt = millis();
    logHeap();
  }
  delay(5);                     // ~200 polls/s, leaves time for other tasks
}
