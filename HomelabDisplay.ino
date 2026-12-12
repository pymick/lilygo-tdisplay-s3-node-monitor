// =============================================================================
//  Homelab status display
//  LilyGO T-Display-S3 (ESP32-S3, 1.9" ST7789 320x170, 8-bit parallel)
//
//  Pulls node_exporter metrics from Prometheus and shows them on the LCD.
//  Configuration: copy config.example.h to config.h and edit it.
//
//  Structure
//    settings.h      config.h + defaults, board pins
//    net.*           Wi-Fi (auto-reconnect), NTP, ArduinoOTA
//    prometheus.*    PromQL queries, node discovery, TCP fallback (own task, core 0)
//    model.*         per-node data shared between the task and the UI
//    ui.*            screens, drawn into a PSRAM sprite (loop task, core 1)
//    buttons.*       debounced short / long press
//
//  The loop below never blocks: all network I/O happens in the background
//  task, so the buttons stay responsive even while Prometheus times out.
// =============================================================================
#include <esp_arduino_version.h>
#include "settings.h"
#include "model.h"
#include "net.h"
#include "prometheus.h"
#include "buttons.h"
#include "ui.h"

#if ESP_ARDUINO_VERSION_MAJOR >= 3
#error "Use the esp32 core 2.0.14 (LilyGO's tested version; TFT_eSPI does not work on 3.x)"
#endif

void setup() {
  Serial.begin(115200);
#if ARDUINO_USB_CDC_ON_BOOT && ARDUINO_USB_MODE
  // Never wait for a USB host to read the log (e.g. powered from a server's
  // USB port with no serial monitor open): drop output instead of blocking.
  Serial.setTxTimeoutMs(0);
#endif
  LOGF("\n[boot] homelab display v%s\n", FW_VERSION);

  model::begin();
  ui::begin();          // shows the boot / orientation screen
  buttons::begin();
  net::begin();         // non-blocking: connects in the background
  prom::begin();        // starts polling once Wi-Fi is up
}

void loop() {
  net::loop();                  // reconnect watchdog, OTA
  ui::handle(buttons::poll());  // button events
  ui::loop();                   // redraw if needed
  delay(5);                     // ~200 polls/s, leaves time for other tasks
}
