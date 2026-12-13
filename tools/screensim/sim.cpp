// Screen simulator: renders the real ui.cpp (with the real model.cpp and your
// user_config.h) on the desktop and saves every screen as a PNG in ./out.
// Run build.ps1 to compile and run it. The demo data is made up below.
#include "../../ui.cpp"   // same translation unit, so the scenarios can set the screen state

#include <map>
#include <string>
#include <vector>

uint32_t g_simMillis = 5UL * 3600 * 1000;   // device up for 5 h
time_t g_simEpoch = 0;
SimSerial Serial;
SimWiFi WiFi;
std::function<void(const TFT_eSprite&)> TFT_eSprite::onPush;

// ------------------------------------------------------------- net stand-in --
namespace net {
bool g_connected = true;
uint32_t g_disconnectedMs = 0;
void begin() {}
void loop() {}
bool connected() { return g_connected; }
bool everConnected() { return true; }
uint32_t disconnectedForMs() { return g_disconnectedMs; }
bool otaActive() { return false; }
}

// ---------------------------------------------------------- setup stand-in --
// The real QR code comes from ESP-IDF; here a fake one with the right shape
// (finder squares + pseudo-random modules) is enough to check the layout.
bool fakeQr(int n, int x, int y) {
  const int e = n - 7;
  auto finder = [](int fx, int fy) {   // 7x7: ring, gap, 3x3 core
    if (fx < 0 || fy < 0 || fx > 6 || fy > 6) return -1;
    if (fx == 0 || fy == 0 || fx == 6 || fy == 6) return 1;
    if (fx == 1 || fy == 1 || fx == 5 || fy == 5) return 0;
    return 1;
  };
  for (int f : {finder(x, y), finder(x - e, y), finder(x, y - e)})
    if (f >= 0) return f == 1;
  if ((x < 8 && y < 8) || (x >= e - 1 && y < 8) || (x < 8 && y >= e - 1)) return false;   // separators
  uint32_t h = (uint32_t)(x * 73856093) ^ (uint32_t)(y * 19349663);
  h ^= h >> 13; h *= 0x5bd1e995; h ^= h >> 15;
  return h & 1;
}

namespace portal {
bool g_active = false, g_phoneOn = false;
Stage g_stage = Stage::Waiting;
const char* g_ssid = "";
uint32_t g_closesMs = 0;
bool active() { return g_active; }
Stage stage() { return g_stage; }
bool phoneOn() { return g_phoneOn; }
const char* apName() { return "HomelabDisplay-1A2B"; }
const char* ssid() { return g_ssid; }
uint32_t closesInMs() { return g_closesMs; }
void start(bool) {}
// join code: version 3 (29); setup page address: version 2 (25)
int qrSize() { return g_phoneOn && (g_stage == Stage::Joined || g_stage == Stage::Failed) ? 25 : 29; }
bool qrModule(int x, int y) { return fakeQr(qrSize(), x, y); }
}

// ------------------------------------------------------ settings stand-in --
namespace webcfg {
bool g_open = false;
uint32_t g_leftMs = 0;
void unlock() {}
bool isOpen() { return g_open; }
uint32_t openForMs() { return g_open ? g_leftMs : 0; }
// "http://192.168.100.200/?k=K7PX2M" is a version 3 code (29)
const char* address() { return net::g_connected ? "192.168.100.200/?k=K7PX2M" : ""; }
int qrSize() { return net::g_connected ? 29 : 0; }
bool qrModule(int x, int y) { return fakeQr(29, x, y); }
}

namespace buttons {
uint32_t g_heldMs = 0;
uint32_t upperHeldMs() { return g_heldMs; }
}

// ---------------------------------------------------------------- PNG out ----
namespace png {
uint32_t crcTab[256];
void initCrc() {
  for (uint32_t n = 0; n < 256; n++) {
    uint32_t c = n;
    for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
    crcTab[n] = c;
  }
}
void be32(std::vector<uint8_t>& v, uint32_t x) {
  for (int s = 24; s >= 0; s -= 8) v.push_back((uint8_t)(x >> s));
}
void chunk(FILE* f, const char* type, const std::vector<uint8_t>& data) {
  std::vector<uint8_t> v;
  be32(v, (uint32_t)data.size());
  v.insert(v.end(), type, type + 4);
  v.insert(v.end(), data.begin(), data.end());
  uint32_t c = 0xFFFFFFFFu;
  for (size_t i = 4; i < v.size(); i++) c = crcTab[(c ^ v[i]) & 0xFF] ^ (c >> 8);
  be32(v, c ^ 0xFFFFFFFFu);
  fwrite(v.data(), 1, v.size(), f);
}
// RGB888, uncompressed deflate blocks (no zlib needed)
bool write(const char* path, int w, int h, const std::vector<uint8_t>& rgb) {
  FILE* f = fopen(path, "wb");
  if (!f) return false;
  static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
  fwrite(sig, 1, 8, f);
  std::vector<uint8_t> ihdr;
  be32(ihdr, w);
  be32(ihdr, h);
  ihdr.insert(ihdr.end(), {8, 2, 0, 0, 0});
  chunk(f, "IHDR", ihdr);
  std::vector<uint8_t> raw;
  for (int y = 0; y < h; y++) {
    raw.push_back(0);
    raw.insert(raw.end(), rgb.begin() + (size_t)y * w * 3, rgb.begin() + (size_t)(y + 1) * w * 3);
  }
  std::vector<uint8_t> z = {0x78, 0x01};
  uint32_t a = 1, b = 0;
  for (uint8_t x : raw) { a = (a + x) % 65521; b = (b + a) % 65521; }
  for (size_t off = 0; off < raw.size();) {
    const size_t n = raw.size() - off > 65535 ? 65535 : raw.size() - off;
    z.push_back(off + n == raw.size() ? 1 : 0);
    z.push_back(n & 0xFF); z.push_back(n >> 8);
    z.push_back(~n & 0xFF); z.push_back((~n >> 8) & 0xFF);
    z.insert(z.end(), raw.begin() + off, raw.begin() + off + n);
    off += n;
  }
  be32(z, (b << 16) | a);
  chunk(f, "IDAT", z);
  chunk(f, "IEND", {});
  fclose(f);
  return true;
}
}  // namespace png

const int SCALE = 3;          // PNGs are enlarged 3x (nearest neighbour) for viewing
std::string g_outDir = "out";
std::string g_shot;

void savePng(const TFT_eSprite& s) {
  const int w = s.width() * SCALE, h = s.height() * SCALE;
  std::vector<uint8_t> rgb((size_t)w * h * 3);
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++) {
      const uint16_t c = s.pixel(x / SCALE, y / SCALE);
      const uint8_t r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
      uint8_t* p = &rgb[((size_t)y * w + x) * 3];
      p[0] = (r << 3) | (r >> 2);
      p[1] = (g << 2) | (g >> 4);
      p[2] = (b << 3) | (b >> 2);
    }
  const std::string path = g_outDir + "/" + g_shot + ".png";
  if (png::write(path.c_str(), w, h, rgb)) printf("  %s\n", path.c_str());
  else fprintf(stderr, "cannot write %s\n", path.c_str());
}

// -------------------------------------------------------------- demo data ----
const uint32_t MIN_MS = 60UL * 1000;

Node& node(const char* inst) { return model::m().nodes[model::find(inst)]; }

void resetModel() {
  Model& m = model::m();
  m.count = 0;
  m.prom = PromState::Online;
  m.promLastOkMs = g_simMillis - 3000;
  m.promLastOkEpoch = g_simEpoch - 3;
  net::g_connected = true;
  net::g_disconnectedMs = 0;
}

void add(const char* inst, const char* name) {
  const int i = model::ensure(inst);
  if (i >= 0 && name) strlcpy(model::m().nodes[i].name, name, sizeof(model::m().nodes[i].name));
}

void setUp(const char* inst, float cpu, float mem, float disk, float temp, float load1,
           float cores, float uptimeDays, float rx, float tx, float sparkAmp, int seed) {
  Node& n = node(inst);
  n.state = NodeState::Up;
  n.promCovered = true;
  n.cpu = cpu; n.mem = mem; n.disk = disk; n.temp = temp;
  n.load1 = load1; n.load5 = load1 * 0.85f; n.load15 = load1 * 0.7f; n.cores = cores;
  n.uptimeS = uptimeDays * 86400.0f;
  n.rxBps = rx; n.txBps = tx;
  n.metricsMs = g_simMillis - 2000;
  for (int k = 0; k < SPARK_POINTS; k++) {
    float v = cpu + sparkAmp * sinf(k * 0.35f + seed) + sparkAmp * 0.5f * sinf(k * 1.3f + seed * 2.0f);
    if (k == SPARK_POINTS - 1) v = cpu;
    n.spark[k] = v < 0 ? 0 : (v > 100 ? 100 : v);
  }
}

void setDown(const char* inst, uint32_t minutesAgo, bool acked) {
  Node& n = node(inst);
  n.state = NodeState::Down;
  n.alertAck = acked;
  n.firstDownMs = g_simMillis - minutesAgo * MIN_MS;
  n.firstDownEpoch = g_simEpoch - (time_t)minutesAgo * 60;
  n.metricsMs = n.firstDownMs - 5000;
}

// Your node map plus made-up machines
void demoLab() {
  resetModel();
  for (int i = 0; i < cfg.nodeMapCount; i++) add(cfg.nodeMap[i].instance, nullptr);
  add("192.168.20.11:9100", "nas");
  add("192.168.20.12:9100", "proxmox-1");
  add("192.168.20.13:9100", "proxmox-2");
  add("192.168.20.14:9100", "pihole");
  add("192.168.20.15:9100", "backup-offsite");
  Model& m = model::m();
  for (int i = 0; i < m.count; i++) {   // your own machines: typical values
    if (m.nodes[i].rackPos >= 0)
      setUp(m.nodes[i].instance, 23, 48, 61, 52, 0.84f, 4, 12.3f, 1.2e6f, 3.4e5f, 12, 1 + i);
  }
  setUp("192.168.20.11:9100", 8, 72, 88, 41, 0.31f, 4, 41.2f, 8.4e6f, 2.1e6f, 5, 3);
  setUp("192.168.20.12:9100", 76, 64, 55, 71, 6.1f, 8, 3.5f, 4.5e5f, 9.8e5f, 20, 5);
  setUp("192.168.20.13:9100", 34, 93, 47, 58, 2.2f, 8, 3.5f, 2.3e5f, 1.1e5f, 15, 7);
  setUp("192.168.20.14:9100", 3, 22, 31, NAN, 0.05f, 4, 88.0f, 1.8e4f, 9.0e3f, 2, 9);
  setUp("192.168.20.15:9100", 12, 30, 67, 45, 0.4f, 2, 6.0f, 0, 5.2e5f, 8, 11);
}

// Only what is in your user_config.h, as it looks right after Prometheus answered
void demoYourConfig() {
  resetModel();
  for (int i = 0; i < cfg.nodeMapCount; i++) add(cfg.nodeMap[i].instance, nullptr);
  Model& m = model::m();
  for (int i = 0; i < m.count; i++)
    setUp(m.nodes[i].instance, 23, 48, 61, 52, 0.84f, 4, 12.3f, 1.2e6f, 3.4e5f, 12, 1 + i);
}

void demoMany() {
  resetModel();
  static const char* names[] = {"router", "switch-core", "nas", "proxmox-1", "proxmox-2",
                                "proxmox-3", "pihole", "k3s-master", "k3s-worker-1", "backup"};
  char inst[32];
  for (int i = 0; i < 10; i++) {
    snprintf(inst, sizeof(inst), "192.168.20.%d:9100", 30 + i);
    add(inst, names[i]);
  }
  for (int i = 0; i < 10; i++) {
    snprintf(inst, sizeof(inst), "192.168.20.%d:9100", 30 + i);
    setUp(inst, 5.0f + i * 9, 20.0f + i * 7, 40, 45, 0.5f, 4, 10, 1e5f, 1e5f, 8, i);
  }
}

// ---------------------------------------------------------------- shots ------
void shot(const char* name, Screen screen, const char* sel = nullptr) {
  g_shot = name;
  s_screen = screen;
  if (sel) strlcpy(s_sel, sel, sizeof(s_sel));
  s_page = 0;
  s_pageAt = g_simMillis;   // no automatic page flip during the shot
  render(g_simMillis);
}

int main(int argc, char** argv) {
  if (argc > 1) g_outDir = argv[1];
  png::initCrc();
  struct tm t = {};
  t.tm_year = 2026 - 1900; t.tm_mon = 11; t.tm_mday = 10; t.tm_hour = 14; t.tm_min = 37;
  g_simEpoch = _mkgmtime(&t);

  cfg_store::begin();   // no flash here: the build defaults from user_config.h
  model::begin();
  ui::begin();
  TFT_eSprite::onPush = savePng;
  printf("Writing screens (%d x %d, shown %dx):\n", W, H, SCALE);

  // Boot / orientation check, then the same with the upper button held
  demoLab();
  shot("01-boot", Screen::Boot);
  s_bootKey = 1;
  shot("02-boot-upper-button-pressed", Screen::Boot);
  s_bootKey = 0;

  demoYourConfig();
  shot("03-overview-your-config", Screen::Overview);

  demoLab();
  shot("04-overview", Screen::Overview);
  shot("05-detail", Screen::Detail, model::m().nodes[0].instance);
  shot("06-detail-busy-node", Screen::Detail, "192.168.20.12:9100");
  shot("07-detail-no-temp-sensor", Screen::Detail, "192.168.20.14:9100");

  setDown("192.168.20.15:9100", 23, false);
  shot("08-alert-node-down", Screen::Overview);
  setDown("192.168.20.13:9100", 4, false);
  shot("09-alert-two-nodes-down", Screen::Overview);
  setDown("192.168.20.15:9100", 23, true);
  setDown("192.168.20.13:9100", 4, true);
  shot("10-overview-after-dismiss", Screen::Overview);
  shot("11-detail-down-node", Screen::Detail, "192.168.20.15:9100");

  // Prometheus gone: last values greyed, up/down from the TCP check on :9100
  demoLab();
  model::m().prom = PromState::Offline;
  model::m().promLastOkMs = g_simMillis - 6 * MIN_MS;
  model::m().promLastOkEpoch = g_simEpoch - 6 * 60;
  for (int i = 0; i < model::m().count; i++) model::m().nodes[i].metricsMs = g_simMillis - 6 * MIN_MS;
  shot("12-overview-monitoring-offline", Screen::Overview);
  shot("13-detail-monitoring-offline", Screen::Detail, "192.168.20.12:9100");

  demoLab();
  net::g_connected = false;
  net::g_disconnectedMs = 42 * 1000;
  for (int i = 0; i < model::m().count; i++) model::m().nodes[i].metricsMs = g_simMillis - 45 * 1000;
  shot("14-overview-wifi-lost", Screen::Overview);

  demoMany();
  shot("15-overview-10-nodes-page-1", Screen::Overview);

  resetModel();
  add("192.168.20.11:9100", "nas");
  add("192.168.20.12:9100", "proxmox-1");
  setUp("192.168.20.11:9100", 8, 72, 88, 41, 0.31f, 4, 41.2f, 8.4e6f, 2.1e6f, 5, 3);
  setUp("192.168.20.12:9100", 76, 64, 55, 71, 6.1f, 8, 3.5f, 4.5e5f, 9.8e5f, 20, 5);
  shot("17-overview-two-nodes", Screen::Overview);

  add("192.168.20.13:9100", "proxmox-2");
  setUp("192.168.20.13:9100", 34, 93, 47, 58, 2.2f, 8, 3.5f, 2.3e5f, 1.1e5f, 15, 7);
  shot("18-overview-three-nodes", Screen::Overview);
  setDown("192.168.20.12:9100", 23, true);
  shot("19-overview-three-nodes-one-down", Screen::Overview);

  // Your single machine: busy, down, and with Prometheus offline
  demoYourConfig();
  setUp(model::m().nodes[0].instance, 91, 74, 61, 78, 3.9f, 4, 12.3f, 1.2e6f, 3.4e5f, 6, 1);
  shot("20-overview-your-config-busy", Screen::Overview);
  demoYourConfig();
  setDown(model::m().nodes[0].instance, 23, true);
  shot("21-overview-your-config-down", Screen::Overview);
  demoYourConfig();
  model::m().prom = PromState::Offline;
  model::m().promLastOkMs = g_simMillis - 6 * MIN_MS;
  model::m().promLastOkEpoch = g_simEpoch - 6 * 60;
  model::m().nodes[0].metricsMs = g_simMillis - 6 * MIN_MS;
  shot("22-overview-your-config-prom-offline", Screen::Overview);

  // Night screen at 23:42: one loop of the animation in 16 frames
  {
    demoYourConfig();
    const time_t day = g_simEpoch;
    const uint32_t ms = g_simMillis;
    g_simEpoch = day + (23 * 60 + 42 - (14 * 60 + 37)) * 60;
    s_lastPress = 0;
    const uint32_t base = (g_simMillis / NIGHT_LOOP_MS) * NIGHT_LOOP_MS;
    // Saver 1 (runner): night-00..15. Savers 2-4: night-<name>-00..15 over
    // one loop (infinite zoom: 2 s).
    static const char* NAMES[] = {"", "", "cube", "tunnel", "zoom"};
    static const uint32_t SPAN[] = {0, NIGHT_LOOP_MS, 3500, 1000000 / 2150 + 1, 2000};
    for (int k = 1; k <= 4; k++) {
      s_nightOn = true;                    // no random pick: force saver k
      s_saver = (uint8_t)k;
      s_saverT0 = base;
      s_saverSeed = 12345;
      for (int f = 0; f < 16; f++) {
        char nm[32];
        if (k == 1) snprintf(nm, sizeof(nm), "night-%02d", f);
        else snprintf(nm, sizeof(nm), "night-%s-%02d", NAMES[k], f);
        g_simMillis = base + f * SPAN[k] / 16;
        g_shot = nm;
        s_screen = Screen::Overview;
        render(g_simMillis);
      }
    }
    g_simEpoch = day;
    g_simMillis = ms;
  }

  // Setup hotspot: first start, opened by the button (closes after 10 min),
  // saved; and the countdown while the upper button is held
  portal::g_active = true;
  shot("23-wifi-setup", Screen::Overview);
  portal::g_closesMs = (9 * 60 + 41) * 1000;
  shot("24-wifi-setup-from-button", Screen::Overview);
  portal::g_stage = portal::Stage::Saved;
  shot("25-wifi-setup-saved", Screen::Overview);
  portal::g_closesMs = 0;
  portal::g_phoneOn = true;
  portal::g_stage = portal::Stage::Joined;
  shot("27-wifi-setup-phone-joined", Screen::Overview);
  portal::g_ssid = "MyHomeNetwork";
  portal::g_stage = portal::Stage::Joining;
  shot("28-wifi-setup-joining", Screen::Overview);
  portal::g_stage = portal::Stage::Failed;
  shot("29-wifi-setup-failed-phone-on", Screen::Overview);
  portal::g_phoneOn = false;
  portal::g_ssid = "A-Really-Long-Network-Name-5G";
  shot("30-wifi-setup-failed-phone-off", Screen::Overview);
  portal::g_ssid = "";
  shot("31-wifi-setup-failed-nothing-picked", Screen::Overview);
  portal::g_active = false;
  portal::g_stage = portal::Stage::Waiting;
  demoLab();
  buttons::g_heldMs = 2300;
  shot("26-hold-for-menu", Screen::Overview);
  buttons::g_heldMs = 0;

  // The menu (upper button held), then the settings page code
  s_menuSel = 0;
  s_menuAt = g_simMillis - 1700;
  shot("32-menu", Screen::Menu);
  webcfg::g_open = true;
  webcfg::g_leftMs = (11 * 60 + 5) * 1000;
  shot("33-menu-page-already-open", Screen::Menu);
  webcfg::g_open = false;
  net::g_connected = false;
  net::g_disconnectedMs = 4 * MIN_MS;
  s_menuSel = 1;
  s_menuAt = g_simMillis - 4200;
  shot("34-menu-no-wifi", Screen::Menu);
  net::g_connected = true;
  webcfg::g_open = true;
  webcfg::g_leftMs = (14 * 60 + 59) * 1000;
  shot("35-settings-page", Screen::Settings);
  net::g_connected = false;
  shot("36-settings-no-wifi", Screen::Settings);
  net::g_connected = true;
  webcfg::g_open = false;

  g_shot = "16-ota-update";
  ui::otaScreen(63, "Receiving firmware");
  // the longest messages fwupdate.cpp shows
  g_shot = "37-update-from-github";
  ui::otaScreen(42, "Downloading 1.10.0", "update --from github");
  g_shot = "38-update-failed";
  ui::otaScreen(-1, "Download has the wrong size, try again later", "update --from github");
  return 0;
}
