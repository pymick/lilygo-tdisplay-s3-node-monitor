#include "net.h"
#include <WiFi.h>
#include <ArduinoOTA.h>
#include "settings.h"
#include "prometheus.h"
#include "ui.h"

namespace {

bool s_wasConnected = false;
bool s_everConnected = false;
bool s_otaStarted = false;
volatile bool s_otaActive = false;
uint32_t s_lostAt = 0;        // millis() when the connection was lost (or boot)
uint32_t s_lastAttempt = 0;

void startWifi() {
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
}

// (Re)start the OTA listener. Restarted after every reconnect because mDNS
// stops answering when the interface goes down.
void startOta() {
  if (s_otaStarted) ArduinoOTA.end();
  ArduinoOTA.setHostname(DEVICE_HOSTNAME);
  if (strlen(OTA_PASSWORD) > 0) ArduinoOTA.setPassword(OTA_PASSWORD);

  ArduinoOTA
      .onStart([]() {
        s_otaActive = true;
        prom::pause(true);            // free the network and CPU for the upload
        LOGF("[ota] start\n");
        ui::otaScreen(0, "Receiving firmware");
      })
      .onProgress([](unsigned int done, unsigned int total) {
        ui::otaScreen(total ? (int)((uint64_t)done * 100 / total) : 0, "Receiving firmware");
      })
      .onEnd([]() {
        LOGF("[ota] done, rebooting\n");
        ui::otaScreen(100, "Done - rebooting");
      })
      .onError([](ota_error_t err) {
        LOGF("[ota] error %u\n", (unsigned)err);
        ui::otaScreen(-1, "Update failed");
        delay(2000);
        s_otaActive = false;
        prom::pause(false);
      });
  ArduinoOTA.begin();
  s_otaStarted = true;
}

void onConnected() {
  LOGF("[wifi] connected: ip %s  rssi %d dBm  channel %d  bssid %s\n",
       WiFi.localIP().toString().c_str(), WiFi.RSSI(), WiFi.channel(),
       WiFi.BSSIDstr().c_str());
  if (!s_everConnected) {
    s_everConnected = true;
    // Clock: NTP if the internet is reachable; Prometheus' timestamps otherwise
    configTzTime(TIME_ZONE, NTP_SERVER_1, NTP_SERVER_2);
  }
  startOta();
  prom::requestRefresh();          // fetch fresh data right away
}

}  // namespace

namespace net {

void begin() {
  WiFi.persistent(false);                          // don't wear flash with credentials
  WiFi.mode(WIFI_MODE_NULL);
  WiFi.setHostname(DEVICE_HOSTNAME);               // must be set before STA starts (core 2.0.x)
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);                            // USB powered: favour low latency
  WiFi.setAutoReconnect(true);
  // Scan all channels and pick the strongest AP with our SSID (mesh/repeaters).
  // Only 2.4 GHz APs are visible to the ESP32, so a shared 2.4/5 GHz SSID works.
  WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);
  WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);

#if defined(STATIC_IP) && defined(STATIC_GATEWAY) && defined(STATIC_SUBNET)
  IPAddress ip, gw, sn, dns;
  ip.fromString(STATIC_IP);
  gw.fromString(STATIC_GATEWAY);
  sn.fromString(STATIC_SUBNET);
  #ifdef STATIC_DNS
  dns.fromString(STATIC_DNS);
  #else
  dns = gw;
  #endif
  WiFi.config(ip, gw, sn, dns);
#endif

  LOGF("[wifi] connecting to \"%s\" as %s\n", WIFI_SSID, DEVICE_HOSTNAME);
  startWifi();
  s_lostAt = s_lastAttempt = millis();
}

void loop() {
  const uint32_t now = millis();
  const bool up = WiFi.status() == WL_CONNECTED;

  if (up && !s_wasConnected) {
    s_wasConnected = true;
    onConnected();
  } else if (!up && s_wasConnected) {
    s_wasConnected = false;
    s_lostAt = s_lastAttempt = now;
    LOGF("[wifi] connection lost, reconnecting\n");
  }

  if (up) {
    ArduinoOTA.handle();
    return;
  }

  // Watchdog on top of the driver's auto-reconnect: restart the attempt
  // periodically, and reboot as a last resort if Wi-Fi stays gone.
  if (now - s_lastAttempt >= WIFI_RETRY_INTERVAL_MS) {
    s_lastAttempt = now;
    LOGF("[wifi] retrying (status %d)\n", (int)WiFi.status());
    WiFi.disconnect();
    startWifi();
  }
  if (WIFI_REBOOT_AFTER_MS > 0 && now - s_lostAt >= WIFI_REBOOT_AFTER_MS) {
    LOGF("[wifi] no connection for too long, rebooting\n");
    delay(100);
    ESP.restart();
  }
}

bool connected() { return WiFi.status() == WL_CONNECTED; }
bool everConnected() { return s_everConnected; }
uint32_t disconnectedForMs() { return connected() ? 0 : millis() - s_lostAt; }
bool otaActive() { return s_otaActive; }

}  // namespace net
