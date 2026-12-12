#include "model.h"
#include <Preferences.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

namespace {

Model s_model;
SemaphoreHandle_t s_mutex = nullptr;
String s_savedList;                       // last list written to NVS

const size_t NODE_MAP_COUNT = sizeof(NODE_MAP) / sizeof(NODE_MAP[0]);

// "192.168.1.10" in NODE_MAP matches instance "192.168.1.10:9100"
bool aliasMatches(const char* alias, const char* instance) {
  if (!alias) return false;
  if (strcmp(alias, instance) == 0) return true;
  if (strchr(alias, ':')) return false;
  size_t n = strlen(alias);
  return strncmp(alias, instance, n) == 0 && instance[n] == ':';
}

int sortKey(const Node& n) { return n.rackPos >= 0 ? n.rackPos : 10000; }

bool before(const Node& a, const Node& b) {
  if (sortKey(a) != sortKey(b)) return sortKey(a) < sortKey(b);
  return strcmp(a.name, b.name) < 0;
}

void sortNodes() {   // insertion sort, the list is tiny and almost sorted
  for (int i = 1; i < s_model.count; i++) {
    Node tmp = s_model.nodes[i];
    int j = i - 1;
    while (j >= 0 && before(tmp, s_model.nodes[j])) {
      s_model.nodes[j + 1] = s_model.nodes[j];
      j--;
    }
    s_model.nodes[j + 1] = tmp;
  }
}

void initNode(Node& n, const char* instance) {
  memset(&n, 0, sizeof(n));
  strlcpy(n.instance, instance, sizeof(n.instance));
  n.rackPos = -1;
  for (size_t i = 0; i < NODE_MAP_COUNT; i++) {
    if (aliasMatches(NODE_MAP[i].instance, instance)) {
      n.rackPos = (int16_t)i;
      strlcpy(n.name, NODE_MAP[i].name, sizeof(n.name));
      break;
    }
  }
  if (n.rackPos < 0) {             // no alias: show the host part of the instance
    strlcpy(n.name, instance, sizeof(n.name));
    char* colon = strrchr(n.name, ':');
    if (colon && !strchr(n.name, ']')) *colon = '\0';
  }
  n.state = NodeState::Unknown;
  n.cpu = n.mem = n.disk = n.temp = NAN;
  n.load1 = n.load5 = n.load15 = n.cores = NAN;
  n.uptimeS = n.rxBps = n.txBps = NAN;
  for (int i = 0; i < SPARK_POINTS; i++) n.spark[i] = NAN;
}

}  // namespace

namespace model {

void begin() {
  s_mutex = xSemaphoreCreateMutex();
  s_model.count = 0;
  s_model.prom = PromState::Unknown;
  s_model.version = 1;

  // 1. Machines listed in NODE_MAP (always shown, in rack order)
  for (size_t i = 0; i < NODE_MAP_COUNT; i++) {
    if (NODE_MAP[i].instance && NODE_MAP[i].instance[0]) ensure(NODE_MAP[i].instance);
  }

  // 2. Machines discovered earlier, so they are known even if Prometheus is
  //    down right after a reboot of the display.
  Preferences prefs;
  if (prefs.begin("homelab", true)) {
    s_savedList = prefs.getString("nodes", "");
    prefs.end();
  }
  int start = 0;
  while (start < (int)s_savedList.length()) {
    int end = s_savedList.indexOf('\n', start);
    if (end < 0) end = s_savedList.length();
    String inst = s_savedList.substring(start, end);
    if (inst.length()) ensure(inst.c_str());
    start = end + 1;
  }
  LOGF("[model] %d nodes known at boot\n", s_model.count);
}

void lock() { xSemaphoreTake(s_mutex, portMAX_DELAY); }
void unlock() { xSemaphoreGive(s_mutex); }
Model& m() { return s_model; }

int find(const char* instance) {
  for (int i = 0; i < s_model.count; i++) {
    if (strcmp(s_model.nodes[i].instance, instance) == 0) return i;
  }
  return -1;
}

int ensure(const char* instance) {
  int idx = find(instance);
  if (idx >= 0) return idx;

  // A NODE_MAP entry written without port ("192.168.1.10") is created with
  // that string at boot. When Prometheus reports "192.168.1.10:9100", the
  // entry takes over the full label instead of appearing twice.
  for (int i = 0; i < s_model.count; i++) {
    Node& n = s_model.nodes[i];
    if (n.rackPos >= 0 && !strchr(n.instance, ':') && aliasMatches(n.instance, instance)) {
      strlcpy(n.instance, instance, sizeof(n.instance));
      s_model.version++;
      return i;
    }
  }

  if (s_model.count >= MAX_NODES) {
    LOGF("[model] MAX_NODES reached, ignoring %s\n", instance);
    return -1;
  }
  initNode(s_model.nodes[s_model.count], instance);
  s_model.count++;
  sortNodes();
  s_model.version++;
  LOGF("[model] added node %s\n", instance);
  return find(instance);
}

void removeAt(int idx) {
  if (idx < 0 || idx >= s_model.count) return;
  LOGF("[model] forgetting node %s\n", s_model.nodes[idx].instance);
  for (int i = idx; i < s_model.count - 1; i++) s_model.nodes[i] = s_model.nodes[i + 1];
  s_model.count--;
  s_model.version++;
}

// Debounce: a node only becomes Down after DOWN_CONFIRMATIONS failed checks
// in a row, and is Up again after the first good one.
void observe(Node& n, bool reachable, uint32_t nowMs) {
  if (reachable) {
    if (n.state != NodeState::Up) {
      if (n.state == NodeState::Down) LOGF("[model] %s is back up\n", n.instance);
      n.state = NodeState::Up;
    }
    n.downVotes = 0;
    n.alertAck = false;          // the next outage alerts again
    n.firstDownMs = 0;
    n.firstDownEpoch = 0;
    return;
  }
  if (n.downVotes == 0) {        // first failure of a possible outage
    n.firstDownMs = nowMs ? nowMs : 1;
    n.firstDownEpoch = timeValid() ? time(nullptr) : 0;
  }
  if (n.downVotes < 255) n.downVotes++;
  if (n.state != NodeState::Down && n.downVotes >= DOWN_CONFIRMATIONS) {
    n.state = NodeState::Down;
    n.alertAck = false;
    LOGF("[model] %s is DOWN\n", n.instance);
  }
}

bool anyUnackedDown() {
  for (int i = 0; i < s_model.count; i++) {
    const Node& n = s_model.nodes[i];
    if (n.state == NodeState::Down && !n.alertAck) return true;
  }
  return false;
}

void ackAllDown() {
  for (int i = 0; i < s_model.count; i++) {
    Node& n = s_model.nodes[i];
    if (n.state == NodeState::Down) n.alertAck = true;
  }
  s_model.version++;
}

int upCount() {
  int c = 0;
  for (int i = 0; i < s_model.count; i++) {
    if (s_model.nodes[i].state == NodeState::Up) c++;
  }
  return c;
}

// Call WITHOUT holding the lock (it takes it briefly, then writes flash).
void saveDiscovered() {
  String list;
  lock();
  for (int i = 0; i < s_model.count; i++) {
    const Node& n = s_model.nodes[i];
    if (n.rackPos >= 0) continue;          // NODE_MAP entries need no saving
    list += n.instance;
    list += '\n';
  }
  unlock();
  if (list == s_savedList) return;         // only write flash when it changed
  Preferences prefs;
  if (prefs.begin("homelab", false)) {
    prefs.putString("nodes", list);
    prefs.end();
    s_savedList = list;
    LOGF("[model] saved discovered node list\n");
  }
}

bool timeValid() { return time(nullptr) > 1700000000; }  // after Nov 2023

}  // namespace model
