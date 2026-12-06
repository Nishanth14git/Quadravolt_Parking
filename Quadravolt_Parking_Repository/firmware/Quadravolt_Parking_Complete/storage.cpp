// Visitor records and event log, saved in LittleFS.
#include "Quadravolt.h"
#include <LittleFS.h>

Event events[MAX_EVENTS];
uint8_t eventCount = 0;
uint32_t epochOffset = 0;          // real time = offset + uptime (set by a browser)
static bool fsOk = false;
static bool dirty = false;
static uint32_t lastSave = 0;

static void addEvent(const Event& e) {
  if (eventCount == MAX_EVENTS) {
    for (int i = 1; i < MAX_EVENTS; i++) events[i - 1] = events[i];
    eventCount--;
  }
  events[eventCount++] = e;
}

void logEvent(const char* type, const String& text) {
  uint32_t up = millis() / 1000;
  Event e = {epochOffset ? epochOffset + up : 0, up, type, text};
  addEvent(e);
  Serial.println(String(type) + ": " + text);
  if (!fsOk) return;
  File f = LittleFS.open("/events.tsv", "a");
  if (!f) return;
  if (f.size() > 40000) {          // keep the log small: one old copy
    f.close();
    LittleFS.remove("/events.old");
    LittleFS.rename("/events.tsv", "/events.old");
    f = LittleFS.open("/events.tsv", "a");
  }
  f.print(String((unsigned long)e.epoch) + "\t" + String((unsigned long)up) + "\t" + type + "\t" + text + "\n");
  f.close();
}

// Split one line at TAB characters.
static int split(const String& line, String* out, int maxParts) {
  int n = 0, start = 0;
  while (n < maxParts) {
    int tab = line.indexOf('\t', start);
    out[n++] = tab < 0 ? line.substring(start) : line.substring(start, tab);
    if (tab < 0) break;
    start = tab + 1;
  }
  return n;
}

void storageSave() {
  dirty = false;
  lastSave = millis();
  if (!fsOk) return;
  File f = LittleFS.open("/visitors.tmp", "w");
  if (!f) return;
  f.print(String((unsigned long)nextNumber) + "\n");
  for (int i = 0; i < visitorCount; i++) {
    const Visitor& v = visitors[i];
    uint32_t parkedMs = v.state == VisitorState::PARKED ? millis() - v.entryAt : 0;
    String s = v.id + "\t" + v.token + "\t" + v.pin + "\t" + v.name + "\t" + v.phone + "\t" +
               v.vehicle + "\t" + v.vehicleType + "\t" + String((int)v.type) + "\t" +
               String((int)v.state) + "\t" + String((int)v.slot) + "\t" +
               String((int)v.hadWrongPark) + "\t" + String((int)v.exitDone) + "\t" +
               String((unsigned long)parkedMs) + "\t" + String((unsigned long)v.minutes) + "\t" +
               String((unsigned long)v.fee) + "\n";
    f.print(s);
  }
  f.close();
  LittleFS.remove("/visitors.tsv");
  LittleFS.rename("/visitors.tmp", "/visitors.tsv");
}

void storageSaveLater() { dirty = true; }

static void loadVisitors() {
  File f = LittleFS.open("/visitors.tsv", "r");
  if (!f) return;
  nextNumber = f.readStringUntil('\n').toInt();
  if (!nextNumber) nextNumber = 1;
  while (f.available() && visitorCount < MAX_VISITORS) {
    String p[15];
    if (split(f.readStringUntil('\n'), p, 15) != 15) continue;
    Visitor v;
    v.id = p[0]; v.token = p[1]; v.pin = p[2]; v.name = p[3]; v.phone = p[4];
    v.vehicle = p[5]; v.vehicleType = p[6];
    long type = p[7].toInt(), state = p[8].toInt(), slot = p[9].toInt();
    if (type < 0 || type > 1 || state < 0 || state > 6 || slot < 0 || slot > 3) continue;
    v.type = (VisitorType)type;
    v.state = (VisitorState)state;
    v.slot = slot;
    v.hadWrongPark = p[10].toInt();
    v.exitDone = p[11].toInt();
    v.entryAt = millis() - (uint32_t)p[12].toInt();   // resume billing (off-time not billed)
    v.minutes = p[13].toInt();
    v.fee = p[14].toInt();
    v.createdAt = v.stateAt = v.exitAt = millis();
    // Pending entries are not trusted after a restart.
    if (v.state == VisitorState::RESERVATION_PENDING || v.state == VisitorState::READY_FOR_ENTRY ||
        v.state == VisitorState::ENTERING) v.state = VisitorState::EXPIRED;
    visitors[visitorCount++] = v;
  }
  f.close();
}

static void loadEvents() {
  File f = LittleFS.open("/events.tsv", "r");
  if (!f) return;
  while (f.available()) {
    String p[4];
    if (split(f.readStringUntil('\n'), p, 4) != 4) continue;
    addEvent({(uint32_t)p[0].toInt(), (uint32_t)p[1].toInt(), p[2], p[3]});
  }
  f.close();
}

void storageBegin() {
  fsOk = LittleFS.begin(false);    // never auto-format: that would erase the web pages
  if (!fsOk) { Serial.println("LittleFS mount FAILED. Upload the data folder."); return; }
  loadVisitors();
  loadEvents();
}

void clearHistory() {
  int n = 0;                       // keep cars that are still inside
  for (int i = 0; i < visitorCount; i++) {
    const Visitor& v = visitors[i];
    bool keep = v.state == VisitorState::RESERVATION_PENDING || v.state == VisitorState::ENTERING ||
                v.state == VisitorState::PARKED || (v.state == VisitorState::COMPLETED && !v.exitDone);
    if (keep) visitors[n++] = v;
  }
  visitorCount = n;
  eventCount = 0;
  if (fsOk) { LittleFS.remove("/events.tsv"); LittleFS.remove("/events.old"); }
  storageSave();
}

void storageUpdate() {
  bool parked = false;
  for (int i = 0; i < visitorCount; i++) if (visitors[i].state == VisitorState::PARKED) parked = true;
  if ((dirty && millis() - lastSave > 2000) || (parked && millis() - lastSave > 60000)) storageSave();
}
