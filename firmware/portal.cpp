#include "portal.h"
#include <WiFi.h>
#include <WiFiManager.h>
#include "cfg.h"
#include "qr.h"
#include "tz_list.h"
#include "ui.h"
#include "webcfg.h"
#include "fwupdate.h"

namespace {

// WiFiManager with two protected parts opened up (the version is pinned in
// platformio.ini, so these stay as they are):
//  - its Wi-Fi event handler, which records background scans. WiFiManager only
//    installs it in autoConnect(), which we don't use.
//  - the submitted form, to show the chosen network on the display.
class SetupManager : public WiFiManager {
 public:
  void listenToWifiEvents() { WiFi_autoReconnect(); }
  String formArg(const char* name) { return server ? server->arg(name) : String(); }
};

SetupManager* s_wm = nullptr;         // created on first use: it brings a web and DNS server
bool s_active = false;
portal::Stage s_stage = portal::Stage::Waiting;
bool s_connected = false;             // WiFiManager joined the chosen network
bool s_phoneOn = false;
bool s_usbJoin = false;               // the Wi-Fi attempt comes over USB (Improv), not from the page
uint32_t s_startedAt = 0, s_timeoutMs = 0, s_restartAt = 0, s_lastPoll = 0;
char s_ap[32];
char s_ssid[33];

// Two QR codes, as the camera apps of iOS and Android understand them:
// "join this Wi-Fi network", then "open the setup page".
QrCode s_qrJoin, s_qrPage;

const QrCode& currentQr() {
  const bool page = s_phoneOn && (s_stage == portal::Stage::Joined || s_stage == portal::Stage::Failed);
  return page ? s_qrPage : s_qrJoin;
}

// ---- the setup page --------------------------------------------------------
// WiFiManager keeps pointers to ids, labels and custom HTML, so everything it
// is given lives as long as the portal (static / heap, never freed).

// A spinner while the next page loads: the Wi-Fi list takes a few seconds
// (a scan), and Save hands over to the display.
const char BUSY_HEAD[] =
    "<style>"
    "#busy{display:none;position:fixed;top:0;left:0;right:0;bottom:0;z-index:9;"
    "background:rgba(6,6,6,.9);color:#fff;flex-direction:column;align-items:center;"
    "justify-content:center;text-align:center;padding:2em}"
    "#busy.on{display:flex}"
    "#busy i{width:3em;height:3em;margin-bottom:1.5em;border:.35em solid #444;"
    "border-top-color:#1fa3ec;border-radius:50%;animation:spin 1s linear infinite}"
    "@keyframes spin{to{transform:rotate(360deg)}}"
    "</style>"
    "<script>"
    "document.addEventListener('submit',function(e){"
    "var a=e.target.getAttribute('action')||'',t;"
    "if(a.indexOf('wifisave')>=0)t='Saving.<br/>The display now joins your Wi-Fi and restarts. "
    "This takes up to 30 seconds: watch the display.';"
    "else if(a.indexOf('wifi')>=0)t='Searching for Wi-Fi networks...';"
    "else return;"
    "var d=document.getElementById('busy');"
    "if(!d){d=document.createElement('div');d.id='busy';document.body.appendChild(d);}"
    "d.innerHTML='<i></i><p>'+t+'</p>';d.className='on';});"
    // back button: the browser may show the old page with the spinner still on
    "window.addEventListener('pageshow',function(){"
    "var d=document.getElementById('busy');if(d)d.className='';});"
    "</script>";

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

// Save was pressed. WiFiManager tries the network right after this, inside
// the same process() call, and blocks for up to 20 s: draw now, the loop
// won't get to it.
void onSavePressed() {
  strlcpy(s_ssid, s_wm->formArg("s").c_str(), sizeof(s_ssid));
  s_stage = portal::Stage::Joining;
  s_connected = false;
  LOGF("[setup] joining \"%s\"\n", s_ssid);
  ui::redrawNow();
}

}  // namespace

namespace portal {

void start(bool withTimeout) {
  if (s_active) return;
  webcfg::lock();                        // the setup page takes over port 80
  snprintf(s_ap, sizeof(s_ap), "HomelabDisplay-%04X", (unsigned)((ESP.getEfuseMac() >> 32) & 0xFFFF));
  char text[64];
  snprintf(text, sizeof(text), "WIFI:T:nopass;S:%s;;", s_ap);
  s_qrJoin.make(text);
  s_qrPage.make("http://192.168.4.1");

  s_wm = new SetupManager();
  s_wm->setDebugOutput(false);           // our own log lines are enough
  s_wm->setConfigPortalBlocking(false);  // keep the display and buttons running
  s_wm->setTitle("Homelab Display");
  s_wm->setDarkMode(true);
  s_wm->setCustomHeadElement(BUSY_HEAD);
  s_wm->setHostname(cfg.hostname);
  s_wm->setConnectTimeout(20);
  s_wm->setShowInfoUpdate(false);        // no firmware upload from the setup hotspot
  s_wm->setAPClientCheck(true);          // the timeout waits while a phone is connected
  static const char* menu[] = {"wifi", "exit"};
  s_wm->setMenu(menu, 2);
  s_wm->setPreSaveConfigCallback(onSavePressed);
  s_wm->setSaveConfigCallback([]() { s_connected = true; });
  // Scan for networks in the background (at start and whenever the start
  // page is opened), so the Wi-Fi list is ready when it is asked for
  s_wm->_preloadwifiscan = true;
  s_wm->_asyncScan = true;
  s_wm->listenToWifiEvents();
  addParams();

  s_timeoutMs = withTimeout ? 10UL * 60UL * 1000UL : 0;   // nobody used it: back to normal
  if (s_timeoutMs) s_wm->setConfigPortalTimeout(s_timeoutMs / 1000);
  WiFi.disconnect();                     // stop the normal connection attempts
  s_wm->startConfigPortal(s_ap);
  s_active = true;
  s_stage = Stage::Waiting;
  s_startedAt = millis();
  LOGF("[setup] hotspot \"%s\" open, setup page at http://192.168.4.1\n", s_ap);
}

void loop() {
  if (!s_active) return;
  s_wm->process();                       // may run a whole join attempt (Save)
  const uint32_t now = millis();

  if (now - s_lastPoll >= 500) {         // phone joined or left the hotspot?
    s_lastPoll = now;
    const bool on = WiFi.softAPgetStationNum() > 0;
    if (on != s_phoneOn) {
      s_phoneOn = on;
      LOGF("[setup] phone %s the hotspot\n", on ? "joined" : "left");
      if (s_stage == Stage::Waiting && on) s_stage = Stage::Joined;
      else if (s_stage == Stage::Joined && !on) s_stage = Stage::Waiting;
    }
    if (on) s_startedAt = now;           // as WiFiManager: no timeout while a phone is on
  }

  if (s_stage == Stage::Joining && !s_usbJoin) {   // the attempt is over
    if (s_connected) {
      saveAll();
      s_stage = Stage::Saved;
      s_restartAt = now + 3000;          // let the phone receive the "saved" page
    } else {
      const uint8_t r = s_wm->getLastConxResult();
      LOGF("[setup] could not join \"%s\" (%s)\n", s_ssid, s_wm->getWLStatusString(r).c_str());
      WiFi.disconnect();                 // stop retrying: keeps the hotspot on its channel
      s_stage = Stage::Failed;
    }
  }
  if (s_stage != Stage::Saved && !s_wm->getConfigPortalActive()) {   // timed out or "exit" pressed
    LOGF("[setup] closed without changes\n");
    s_restartAt = now;
    s_stage = Stage::Saved;              // just restart, as after a save
  }
  if (s_stage == Stage::Saved && (int32_t)(now - s_restartAt) >= 0) {
    LOGF("[setup] restarting\n");
    fwupdate::markGood();                // someone just used the hotspot
    delay(100);
    ESP.restart();
  }
}

void usbJoining(const char* ssid) {
  if (!s_active) return;
  strlcpy(s_ssid, ssid, sizeof(s_ssid));
  s_usbJoin = true;
  s_stage = Stage::Joining;
}

void usbJoinFailed() {
  if (!s_active) return;
  s_usbJoin = false;
  s_stage = Stage::Failed;
}

void close() {
  if (!s_active) return;
  s_active = false;                      // first, so loop() doesn't take this for a timeout
  s_usbJoin = false;
  s_wm->stopConfigPortal();              // hotspot off; a Wi-Fi connection stays up
  LOGF("[setup] hotspot closed, on Wi-Fi now\n");
}

bool active() { return s_active; }
Stage stage() { return s_stage; }
bool phoneOn() { return s_phoneOn; }
const char* apName() { return s_ap; }
const char* ssid() { return s_ssid; }

uint32_t closesInMs() {
  if (!s_active || !s_timeoutMs) return 0;
  const uint32_t t = millis() - s_startedAt;
  return t >= s_timeoutMs ? 1 : s_timeoutMs - t;
}

int qrSize() { return currentQr().n; }
bool qrModule(int x, int y) { return currentQr().module(x, y); }

}  // namespace portal
