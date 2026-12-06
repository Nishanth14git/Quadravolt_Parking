/*
  QUADRAVOLT PARKING - Stage 2A 
  ESP32-WROOM-32 | Sensor + 74HC595 + local web API foundation

  IMPORTANT:
  - This stage deliberately does NOT move the gate servos yet.
  
  - It does NOT initialise the OLED yet.
  - Verify the 74HC595 IC part number and power/output limits before use.
  - Existing wiring is preserved; pin map below is based on the user's photos.
  - Requires ArduinoJson 7.x.
*/
 
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include <LittleFS.h>
 
// ---------------- Wi-Fi ----------------
const char* WIFI_NAME = "Quadravolt Wi-Fi";
const char* WIFI_PASSWORD = "CHANGE_ME_WIFI_PASSWORD";

WebServer server(80);
DNSServer dnsServer;
Preferences preferences;
const byte DNS_PORT = 53;

// ---------------- Confirmed GPIO map ----------------
const uint8_t SLOT_IR[4] = {34, 35, 27, 14}; // P1..P4
const uint8_t ENTRY_IR = 32;
const uint8_t EXIT_IR  = 33;

const uint8_t SR_DATA  = 23;
const uint8_t SR_CLOCK = 18;
const uint8_t SR_LATCH = 19;

const uint8_t BUZZER_DRIVER = 13; // active buzzer driver input

// Servo signal pins are reserved for a later separately-tested stage:
// entry servo GPIO25, exit servo GPIO26.
// OLED: SDA GPIO21, SCL GPIO22.

// ---------------- Sensor configuration ----------------
// User reports IR calibration completed. LOW is treated as detected.
// If your module's verified output is opposite, change only this constant.
const uint8_t DETECTED_STATE = LOW;
const uint32_t SENSOR_SAMPLE_MS = 25;
const uint8_t STABLE_SAMPLES = 4;

const char* SLOT_NAMES[4] = {"P1", "P2", "P3", "P4"};

// Set this array to the actual physical nearest-to-entrance order after
// confirming the model layout. Current safe default is P1, P2, P3, P4.
const uint8_t ALLOCATION_PRIORITY[4] = {0, 1, 2, 3};

bool rawOccupied[4] = {false, false, false, false};
bool occupied[4] = {false, false, false, false};
uint8_t sampleCount[4] = {0, 0, 0, 0};
uint32_t lastSensorSample = 0;

bool entryDetected = false;
bool exitDetected = false;

// ---------------- LED mapping ----------------
// Each 74HC595: Q0..Q2 = Red/Yellow/Green for first slot;
// Q3..Q5 = Red/Yellow/Green for second slot.
// IC1 controls P1 and P3. IC2 controls P2 and P4.
// Because IC1 Q7S (pin 9) feeds IC2 DS (pin 14), shift IC2 byte first,
// then IC1 byte. IC1 Q6/Q7 and IC2 Q6/Q7 remain off.
const uint8_t LED_RED    = 0;
const uint8_t LED_YELLOW = 1;
const uint8_t LED_GREEN  = 2;

uint8_t ic1Bits = 0;
uint8_t ic2Bits = 0;

struct Visitor {
  String id;
  String token;
  String name;
  String phone;
  String vehicle;
  String vehicleType;
  String slot;
  String kind;
  String status;
  uint32_t createdAt;
  uint32_t expiresAt;
  uint32_t entryAt;
  uint32_t exitAt;
};

const uint8_t MAX_VISITORS = 20;
Visitor visitors[MAX_VISITORS];
uint8_t visitorCount = 0;
uint32_t nextReservationNumber = 1;
uint32_t nextWalkinNumber = 1;

int slotIndex(const String& slot) {
  for (int i = 0; i < 4; i++) if (slot == SLOT_NAMES[i]) return i;
  return -1;
}

bool isActiveReservation(const Visitor& v) {
  return v.kind == "Reservation" &&
         (v.status == "Reserved" || v.status == "ArrivedWaiting" ||
          v.status == "ReadyForEntry");
}

bool slotReserved(const String& slot) {
  for (uint8_t i = 0; i < visitorCount; i++) {
    if (visitors[i].slot == slot && isActiveReservation(visitors[i])) return true;
  }
  return false;
}

void setOutputBit(uint8_t &bits, uint8_t bit, bool on) {
  if (on) bits |= (1U << bit);
  else bits &= ~(1U << bit);
}

void setSlotLED(uint8_t &registerBits, uint8_t base, bool isOccupied, bool isReserved) {
  setOutputBit(registerBits, base + LED_RED, false);
  setOutputBit(registerBits, base + LED_YELLOW, false);
  setOutputBit(registerBits, base + LED_GREEN, false);

  if (isOccupied) setOutputBit(registerBits, base + LED_RED, true);
  else if (isReserved) setOutputBit(registerBits, base + LED_YELLOW, true);
  else setOutputBit(registerBits, base + LED_GREEN, true);
}

void writeShiftRegisters() {
  digitalWrite(SR_LATCH, LOW);
  shiftOut(SR_DATA, SR_CLOCK, MSBFIRST, ic2Bits);
  shiftOut(SR_DATA, SR_CLOCK, MSBFIRST, ic1Bits);
  digitalWrite(SR_LATCH, HIGH);
}

void updateLEDs() {
  ic1Bits = 0;
  ic2Bits = 0;

  // IC1: P1 then P3
  setSlotLED(ic1Bits, 0, occupied[0], slotReserved("P1"));
  setSlotLED(ic1Bits, 3, occupied[2], slotReserved("P3"));

  // IC2: P2 then P4
  setSlotLED(ic2Bits, 0, occupied[1], slotReserved("P2"));
  setSlotLED(ic2Bits, 3, occupied[3], slotReserved("P4"));

  writeShiftRegisters();
}

void sampleSensors() {
  uint32_t now = millis();
  if (now - lastSensorSample < SENSOR_SAMPLE_MS) return;
  lastSensorSample = now;

  for (int i = 0; i < 4; i++) {
    bool detected = (digitalRead(SLOT_IR[i]) == DETECTED_STATE);
    if (detected == rawOccupied[i]) {
      if (sampleCount[i] < STABLE_SAMPLES) sampleCount[i]++;
    } else {
      rawOccupied[i] = detected;
      sampleCount[i] = 1;
    }
    if (sampleCount[i] >= STABLE_SAMPLES) occupied[i] = rawOccupied[i];
  }

  entryDetected = (digitalRead(ENTRY_IR) == DETECTED_STATE);
  exitDetected = (digitalRead(EXIT_IR) == DETECTED_STATE);
  updateLEDs();
}

String generateToken() {
  // 128 bits from ESP32 hardware RNG; token is an opaque bearer credential.
  char token[33];
  for (int i = 0; i < 4; i++) {
    uint32_t r = esp_random();
    snprintf(token + (i * 8), 9, "%08lX", (unsigned long)r);
  }
  return String(token);
}

String generateID(bool reservation) {
  char id[20];
  if (reservation) {
    snprintf(id, sizeof(id), "RESERV-%03lu", (unsigned long)nextReservationNumber++);
  } else {
    snprintf(id, sizeof(id), "WALK-%03lu", (unsigned long)nextWalkinNumber++);
  }
  return String(id);
}

void saveState() {
  JsonDocument doc;
  doc["nextReservation"] = nextReservationNumber;
  doc["nextWalkin"] = nextWalkinNumber;
  JsonArray arr = doc["visitors"].to<JsonArray>();
  for (uint8_t i = 0; i < visitorCount; i++) {
    JsonObject o = arr.add<JsonObject>();
    o["id"] = visitors[i].id;
    o["token"] = visitors[i].token;
    o["name"] = visitors[i].name;
    o["phone"] = visitors[i].phone;
    o["vehicle"] = visitors[i].vehicle;
    o["vehicleType"] = visitors[i].vehicleType;
    o["slot"] = visitors[i].slot;
    o["kind"] = visitors[i].kind;
    o["status"] = visitors[i].status;
    o["createdAt"] = visitors[i].createdAt;
    o["expiresAt"] = visitors[i].expiresAt;
    o["entryAt"] = visitors[i].entryAt;
    o["exitAt"] = visitors[i].exitAt;
  }
  String out;
  serializeJson(doc, out);
  preferences.putString("db", out);
}

void loadState() {
  String saved = preferences.getString("db", "");
  if (!saved.length()) return;
  JsonDocument doc;
  if (deserializeJson(doc, saved)) {
    Serial.println("Stored visitor data invalid; starting empty.");
    return;
  }
  nextReservationNumber = doc["nextReservation"] | 1UL;
  nextWalkinNumber = doc["nextWalkin"] | 1UL;
  JsonArray arr = doc["visitors"].as<JsonArray>();
  for (JsonObject o : arr) {
    if (visitorCount >= MAX_VISITORS) break;
    Visitor &v = visitors[visitorCount++];
    v.id = o["id"] | "";
    v.token = o["token"] | "";
    v.name = o["name"] | "";
    v.phone = o["phone"] | "";
    v.vehicle = o["vehicle"] | "";
    v.vehicleType = o["vehicleType"] | "Car";
    v.slot = o["slot"] | "";
    v.kind = o["kind"] | "";
    v.status = o["status"] | "";
    v.createdAt = o["createdAt"] | 0UL;
    v.expiresAt = o["expiresAt"] | 0UL;
    v.entryAt = o["entryAt"] | 0UL;
    v.exitAt = o["exitAt"] | 0UL;
  }
  // Safety: after reboot, do not assume a previous millis() deadline is valid.
  // Any reservation that was only in the temporary Reserved state is expired.
  // ArrivedWaiting / ReadyForEntry records remain protected for operator review.
  bool changed = false;
  for (uint8_t i = 0; i < visitorCount; i++) {
    if (visitors[i].status == "Reserved") {
      visitors[i].status = "ExpiredAfterRestart";
      changed = true;
    }
  }
  if (changed) saveState();
}

void sendJson(int code, JsonDocument &doc) {
  String out;
  serializeJson(doc, out);
  server.send(code, "application/json", out);
}

void sendError(int code, const String& message) {
  JsonDocument doc;
  doc["success"] = false;
  doc["message"] = message;
  sendJson(code, doc);
}

void sendVisitor(Visitor &v) {
  JsonDocument doc;
  doc["success"] = true;
  doc["id"] = v.id;
  doc["name"] = v.name;
  doc["slot"] = v.slot;
  doc["kind"] = v.kind;
  doc["status"] = v.status;
  doc["token"] = v.token;
  doc["createdAt"] = v.createdAt;
  doc["expiresAt"] = v.expiresAt;
  sendJson(200, doc);
}

String allocateSlot() {
  sampleSensors();
  for (int p = 0; p < 4; p++) {
    int i = ALLOCATION_PRIORITY[p];
    if (!occupied[i] && !slotReserved(SLOT_NAMES[i])) return SLOT_NAMES[i];
  }
  return "";
}

void handleStatus() {
  sampleSensors();
  JsonDocument doc;
  JsonArray slots = doc["slots"].to<JsonArray>();
  int freeCount = 0, occCount = 0, resCount = 0;
  for (int i = 0; i < 4; i++) {
    bool reserved = slotReserved(SLOT_NAMES[i]);
    JsonObject s = slots.add<JsonObject>();
    s["name"] = SLOT_NAMES[i];
    s["occupied"] = occupied[i];
    s["reserved"] = reserved;
    s["status"] = occupied[i] ? "Occupied" : reserved ? "Reserved" : "Available";
    if (occupied[i]) occCount++;
    else if (reserved) resCount++;
    else freeCount++;
  }
  doc["success"] = true;
  doc["available"] = freeCount;
  doc["occupied"] = occCount;
  doc["reserved"] = resCount;
  doc["total"] = 4;
  doc["entryDetected"] = entryDetected;
  doc["exitDetected"] = exitDetected;
  sendJson(200, doc);
}

void createVisitor(bool reservation) {
  if (visitorCount >= MAX_VISITORS) return sendError(507, "Visitor record capacity reached.");
  JsonDocument req;
  if (deserializeJson(req, server.arg("plain"))) return sendError(400, "Invalid JSON.");
  String name = req["name"] | "";
  String phone = req["phone"] | "";
  String vehicle = req["vehicle"] | "";
  String vehicleType = req["vehicleType"] | "Car";
  name.trim(); phone.trim(); vehicle.trim();
  if (!name.length() || !vehicle.length()) return sendError(400, "Name and vehicle registration are required.");

  String slot = allocateSlot();
  if (!slot.length()) return sendError(409, "LOT FULL. No eligible slot is available.");

  Visitor &v = visitors[visitorCount++];
  v.id = generateID(reservation);
  v.token = generateToken();
  v.name = name; v.phone = phone; v.vehicle = vehicle;
  v.vehicleType = vehicleType; v.slot = slot;
  v.kind = reservation ? "Reservation" : "WalkIn";
  v.status = reservation ? "Reserved" : "AwaitingEntry";
  v.createdAt = millis();
  v.expiresAt = reservation ? millis() + 120000UL : 0;
  v.entryAt = 0; v.exitAt = 0;
  saveState();
  sendVisitor(v);
}

void handleReserve() { createVisitor(true); }
void handleWalkin() { createVisitor(false); }

void handleVisitor() {
  String id = server.arg("id");
  for (uint8_t i = 0; i < visitorCount; i++) {
    if (visitors[i].id == id) return sendVisitor(visitors[i]);
  }
  sendError(404, "Visitor not found.");
}

void expireReservations() {
  bool changed = false;
  for (uint8_t i = 0; i < visitorCount; i++) {
    Visitor &v = visitors[i];
    if (v.status == "Reserved" && (int32_t)(millis() - v.expiresAt) >= 0) {
      v.status = "Expired";
      changed = true;
    }
  }
  if (changed) saveState();
}

void handleVerifyQR() {
  JsonDocument req;
  if (deserializeJson(req, server.arg("plain"))) return sendError(400, "Invalid JSON.");
  String token = req["token"] | "";
  if (token.length() != 32) return sendError(400, "Malformed QR token.");

  for (uint8_t i = 0; i < visitorCount; i++) {
    Visitor &v = visitors[i];
    if (v.token != token) continue;
    if (v.kind != "Reservation") return sendError(403, "This pass is not a reservation.");
    if (v.status == "Expired" || v.status == "ExpiredAfterRestart") return sendError(410, "Reservation expired. Please contact the attendant.");
    if (v.status == "CheckedIn" || v.status == "Parked" || v.status == "Completed") return sendError(409, "This QR has already been used.");

    int si = slotIndex(v.slot);
    sampleSensors();
    if (si < 0) return sendError(500, "Stored slot assignment invalid.");

    if (occupied[si]) {
      if (v.status == "Reserved") v.status = "ArrivedWaiting";
      saveState();
      JsonDocument out;
      out["success"] = true;
      out["authorised"] = false;
      out["status"] = "VALID_PASS_SLOT_OCCUPIED";
      out["message"] = "Valid pass. Allocated slot is occupied; gate remains closed. Reservation protected.";
      out["id"] = v.id;
      out["slot"] = v.slot;
      sendJson(200, out);
      return;
    }

    v.status = "ReadyForEntry";
    saveState();
    JsonDocument out;
    out["success"] = true;
    out["authorised"] = true;
    out["status"] = "READY_FOR_ENTRY";
    out["message"] = "Valid pass and allocated slot is clear. Entry may be authorised by the gate-control stage.";
    out["id"] = v.id;
    out["slot"] = v.slot;
    sendJson(200, out);
    return;
  }
  sendError(404, "QR token not recognised.");
}

void serveFile(const char* path, const char* type) {
  if (!LittleFS.exists(path)) {
    server.send(404, "text/plain", "Missing file in LittleFS: " + String(path));
    return;
  }
  File f = LittleFS.open(path, "r");
  server.streamFile(f, type);
  f.close();
}

void setupRoutes() {
  server.on("/", HTTP_GET, [](){ serveFile("/index.html", "text/html"); });
  server.on("/scanner", HTTP_GET, [](){ serveFile("/scanner.html", "text/html"); });
  server.on("/scan", HTTP_GET, [](){ serveFile("/scanner.html", "text/html"); });
  server.on("/admin", HTTP_GET, [](){ serveFile("/admin.html", "text/html"); });
  server.on("/api/status", HTTP_GET, handleStatus);
  server.on("/api/reserve", HTTP_POST, handleReserve);
  server.on("/api/walkin", HTTP_POST, handleWalkin);
  server.on("/api/visitor", HTTP_GET, handleVisitor);
  server.on("/api/verify-qr", HTTP_POST, handleVerifyQR);
  // Common captive-portal probes. DNS wildcard sends these hostnames to this ESP32;
  // these HTTP handlers then direct the phone to the visitor page.
  auto portalRedirect = []() {
    server.sendHeader("Cache-Control", "no-store");
    server.sendHeader("Location", "http://192.168.4.1/", true);
    server.send(302, "text/plain", "Opening Quadravolt Parking visitor page...");
  };
  server.on("/generate_204", HTTP_GET, portalRedirect);              // Android
  server.on("/gen_204", HTTP_GET, portalRedirect);                    // Android variants
  server.on("/hotspot-detect.html", HTTP_GET, portalRedirect);        // Apple
  server.on("/library/test/success.html", HTTP_GET, portalRedirect);  // Apple variants
  server.on("/success.txt", HTTP_GET, portalRedirect);                // Windows
  server.on("/connecttest.txt", HTTP_GET, portalRedirect);            // Windows
  server.on("/ncsi.txt", HTTP_GET, portalRedirect);                   // Windows
  server.on("/canonical.html", HTTP_GET, portalRedirect);             // ChromeOS variants
  server.on("/kindle-wifi/wifistub.html", HTTP_GET, portalRedirect);  // Kindle variants
  server.on("/portal", HTTP_GET, portalRedirect);
  server.onNotFound([](){
    if (server.uri().startsWith("/api/")) sendError(404, "API route not found.");
    else { server.sendHeader("Location", "http://192.168.4.1/"); server.send(302); }
  });
  server.begin();
}

void setup() {
  Serial.begin(115200);
  delay(500);

  for (int i = 0; i < 4; i++) pinMode(SLOT_IR[i], INPUT);
  pinMode(ENTRY_IR, INPUT);
  pinMode(EXIT_IR, INPUT);
  pinMode(SR_DATA, OUTPUT);
  pinMode(SR_CLOCK, OUTPUT);
  pinMode(SR_LATCH, OUTPUT);
  pinMode(BUZZER_DRIVER, OUTPUT);
  digitalWrite(BUZZER_DRIVER, LOW);
  digitalWrite(SR_CLOCK, LOW);
  digitalWrite(SR_LATCH, HIGH);

  preferences.begin("quadra", false);
  loadState();

  if (!LittleFS.begin(true)) Serial.println("LittleFS mount failed.");
  else Serial.println("LittleFS mounted.");

  WiFi.mode(WIFI_AP);
  if (!WiFi.softAP(WIFI_NAME, WIFI_PASSWORD)) {
    Serial.println("Wi-Fi AP startup failed.");
  } else {
    dnsServer.start(DNS_PORT, "*", WiFi.softAPIP());
    Serial.print("Wi-Fi: "); Serial.println(WIFI_NAME);
    Serial.print("Open: http://"); Serial.println(WiFi.softAPIP());
  }

  sampleSensors();
  updateLEDs();
  setupRoutes();
  Serial.println("Quadravolt Parking Stage 2A ready.");
}

void loop() {
  dnsServer.processNextRequest();
  server.handleClient();
  sampleSensors();
  expireReservations();
}
