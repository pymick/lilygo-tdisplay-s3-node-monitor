#include "portal.h"
#include <WiFi.h>
#include <WiFiManager.h>
#include <qrcode.h>          // ESP-IDF's QR code generator, part of the esp32 core
#include "cfg.h"
#include "tz_list.h"

namespace {

WiFiManager* s_wm = nullptr;          // created on first use: it brings a web and DNS server
bool s_active = false;
volatile bool s_connected = false;    // WiFiManager joined the chosen network
bool s_saved = false;
uint32_t s_startedAt = 0, s_timeoutMs = 0, s_restartAt = 0;
char s_ap[32];

// QR code: "join this Wi-Fi network" (WIFI:...;; is understood by the
// camera apps of iOS and Android)
const int QR_MAX = 41;                // up to version 6, plenty for an SSID
uint8_t s_qr[QR_MAX * QR_MAX];
int s_qrSize = 0;

void qrCopy(esp_qrcode_handle_t q) {
  const int n = esp_qrcode_get_size(q);
  if (n > QR_MAX) return;
  for (int y = 0; y < n; y++)
    for (int x = 0; x < n; x++) s_qr[y * n + x] = esp_qrcode_get_module(q, x, y) ? 1 : 0;
  s_qrSize = n;
}

void makeQr() {
  char text[64];
  snprintf(text, sizeof(text), "WIFI:T:nopass;S:%s;;", s_ap);
  esp_qrcode_config_t c;
  c.display_func = qrCopy;
  c.max_qrcode_version = 6;
  c.qrcode_ecc_level = ESP_QRCODE_ECC_MED;
  if (esp_qrcode_generate(&c, text) != ESP_OK) s_qrSize = 0;
}

// ---- the setup page --------------------------------------------------------
// WiFiManager keeps pointers to ids, labels and custom HTML, so everything it
// is given lives as long as the portal (static / heap, never freed).

WiFiManagerParameter* p_head;
WiFiManagerParameter* p_host;
WiFiManagerParameter* p_port;
WiFiManagerParameter* p_job;
WiFiManagerParameter* p_tzSelect;
WiFiManagerParameter* p_tz;
String s_tzHtml;
char s_portText[8];

void appendEscaped(String& out, const char* s) {
  for (; *s; s++) {
    switch (*s) {
      case '&': out += "&amp;"; break;
      case '<': out += "&lt;"; break;
      case '>': out += "&gt;"; break;
      case '\'': out += "&#39;"; break;
      case '"': out += "&quot;"; break;
      default: out += *s;
    }
  }
}

// A dropdown that copies the chosen POSIX string into the hidden field "tz",
// which is the one WiFiManager reads. Empty = keep the current time zone.
void buildTzSelect() {
  s_tzHtml = "<label for='tzsel'>Time zone</label>"
             "<select id='tzsel' onchange=\"document.getElementById('tz').value=this.value\">"
             "<option value=''>keep: ";
  const char* current = cfg.tz;
  for (int i = 0; i < TZ_COUNT; i++) {
    if (strcmp(TZ_LIST[i].posix, cfg.tz) == 0) {
      current = TZ_LIST[i].name;
      break;
    }
  }
  appendEscaped(s_tzHtml, current);
  s_tzHtml += "</option>";
  for (int i = 0; i < TZ_COUNT; i++) {
    s_tzHtml += "<option value='";
    appendEscaped(s_tzHtml, TZ_LIST[i].posix);
    s_tzHtml += "'>";
    appendEscaped(s_tzHtml, TZ_LIST[i].name);
    s_tzHtml += "</option>";
  }
  s_tzHtml += "</select>";
}

void addParams() {
  snprintf(s_portText, sizeof(s_portText), "%u", (unsigned)cfg.promPort);
  buildTzSelect();
  p_head = new WiFiManagerParameter(
      "<br/><h3>Prometheus</h3>"
      "<p>Where the display reads its data. See deploy/README.md in the repository.</p>");
  p_host = new WiFiManagerParameter("prom_host", "Prometheus IP or name (without http:// and port)",
                                    cfg.promHost, 63,
                                    "placeholder='192.168.1.20' pattern='[^:/ ]*' "
                                    "title='Only the IP or name, without http:// and :port'");
  p_port = new WiFiManagerParameter("prom_port", "Port", s_portText, 5,
                                    "type='number' min='1' max='65535'");
  p_job = new WiFiManagerParameter("prom_job",
                                   "Job of node_exporter: node (Docker Compose), node-exporter (Kubernetes)",
                                   cfg.promJob, 63, "placeholder='node'");
  p_tzSelect = new WiFiManagerParameter(s_tzHtml.c_str());
  p_tz = new WiFiManagerParameter("tz", "", "", 63, "type='hidden'", WFM_NO_LABEL);
  s_wm->addParameter(p_head);
  s_wm->addParameter(p_host);
  s_wm->addParameter(p_port);
  s_wm->addParameter(p_job);
  s_wm->addParameter(p_tzSelect);
  s_wm->addParameter(p_tz);
}

// Store what the setup page delivered. Wi-Fi comes from the connection
// WiFiManager just made, so only working credentials are saved.
void saveAll() {
  String err;
  auto put = [&err](const char* key, const String& value) {
    if (!cfg_store::set(key, value.c_str(), err)) LOGF("[setup] %s not saved: %s\n", key, err.c_str());
  };
  put("wifi_ssid", WiFi.SSID());
  put("wifi_pass", WiFi.psk());          // empty for open networks
  if (p_host->getValue()[0]) put("prom_host", p_host->getValue());
  if (p_port->getValue()[0]) put("prom_port", p_port->getValue());
  if (p_job->getValue()[0]) put("prom_job", p_job->getValue());
  if (p_tz->getValue()[0]) put("tz", p_tz->getValue());
  LOGF("[setup] saved, joined \"%s\"\n", WiFi.SSID().c_str());
}

}  // namespace

namespace portal {

void start(bool withTimeout) {
  if (s_active) return;
  snprintf(s_ap, sizeof(s_ap), "HomelabDisplay-%04X", (unsigned)((ESP.getEfuseMac() >> 32) & 0xFFFF));
  makeQr();

  s_wm = new WiFiManager();
  s_wm->setDebugOutput(false);           // our own log lines are enough
  s_wm->setConfigPortalBlocking(false);  // keep the display and buttons running
  s_wm->setTitle("Homelab Display");
  s_wm->setDarkMode(true);
  s_wm->setHostname(cfg.hostname);
  s_wm->setConnectTimeout(20);
  s_wm->setShowInfoUpdate(false);        // no firmware upload from the setup hotspot
  static const char* menu[] = {"wifi", "exit"};
  s_wm->setMenu(menu, 2);
  s_wm->setSaveConfigCallback([]() { s_connected = true; });
  addParams();

  s_timeoutMs = withTimeout ? 10UL * 60UL * 1000UL : 0;   // nobody used it: back to normal
  if (s_timeoutMs) s_wm->setConfigPortalTimeout(s_timeoutMs / 1000);
  WiFi.disconnect();                     // stop the normal connection attempts
  s_wm->startConfigPortal(s_ap);
  s_active = true;
  s_startedAt = millis();
  LOGF("[setup] hotspot \"%s\" open, setup page at http://192.168.4.1\n", s_ap);
}

void loop() {
  if (!s_active) return;
  s_wm->process();
  const uint32_t now = millis();
  if (s_connected && !s_saved) {
    saveAll();
    s_saved = true;
    s_restartAt = now + 3000;            // let the phone receive the "saved" page
  }
  if (!s_saved && !s_wm->getConfigPortalActive()) {   // timed out or "exit" pressed
    LOGF("[setup] closed without changes\n");
    s_restartAt = now;
    s_saved = true;                      // just restart, as after a save
  }
  if (s_saved && (int32_t)(now - s_restartAt) >= 0) {
    LOGF("[setup] restarting\n");
    delay(100);
    ESP.restart();
  }
}

bool active() { return s_active; }
bool saved() { return s_saved; }
const char* apName() { return s_ap; }

uint32_t closesInMs() {
  if (!s_active || !s_timeoutMs) return 0;
  const uint32_t t = millis() - s_startedAt;
  return t >= s_timeoutMs ? 1 : s_timeoutMs - t;
}

int qrSize() { return s_qrSize; }
bool qrModule(int x, int y) {
  return x >= 0 && y >= 0 && x < s_qrSize && y < s_qrSize && s_qr[y * s_qrSize + x];
}

}  // namespace portal
