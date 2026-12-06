#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <ArduinoJson.h>

// ========================================
// ASTERIX WIFIP
// ========================================

const char* WIFI_NAME = "Quadravolt Parking";
const char* WIFI_PASSWORD = "CHANGE_ME_WIFI_PASSWORD";

WebServer server(80);
DNSServer dnsServer;
Preferences preferences;

const byte DNS_PORT = 53;

// ========================================
// PARKING SENSOR PINS
// ========================================

const int IR_PINS[4] = {34, 35, 36, 39};
const char* SLOT_NAMES[4] = {"P1", "P2", "P3", "P4"};

const int DETECTED_STATE = LOW;

// ========================================
// PARKING DATA
// ========================================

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
  unsigned long createdAt;
  unsigned long expiresAt;
  unsigned long entryAt;
  unsigned long exitAt;
};

const int MAX_VISITORS = 20;

Visitor visitors[MAX_VISITORS];
int visitorCount = 0;
int nextVisitorNumber = 1;

bool occupied[4] = {false, false, false, false};

// ========================================
// HELPERS
// ========================================

int slotIndex(String slot) {
  for (int i = 0; i < 4; i++) {
    if (slot == SLOT_NAMES[i]) return i;
  }
  return -1;
}

void readSensors() {
  for (int i = 0; i < 4; i++) {
    occupied[i] =
      (digitalRead(IR_PINS[i]) == DETECTED_STATE);
  }
}

bool isReserved(String slot) {
  for (int i = 0; i < visitorCount; i++) {
    if (visitors[i].slot == slot &&
        visitors[i].status == "Reserved" &&
        millis() < visitors[i].expiresAt) {
      return true;
    }
  }
  return false;
}

String allocateSlot() {
  readSensors();

  for (int i = 0; i < 4; i++) {
    if (!occupied[i] && !isReserved(SLOT_NAMES[i])) {
      return SLOT_NAMES[i];
    }
  }

  return "";
}

String generateID() {
  char id[12];
  snprintf(id, sizeof(id), "V%03d", nextVisitorNumber++);
  return String(id);
}

String generateToken() {
  uint32_t a = esp_random();
  uint32_t b = esp_random();

  char token[20];

  snprintf(token, sizeof(token), "%08lX%08lX",
           (unsigned long)a, (unsigned long)b);

  return String(token);
}

// ========================================
// LOCAL PERSISTENT STORAGE
// ========================================

void saveVisitors() {
  JsonDocument doc;
  JsonArray array = doc["visitors"].to<JsonArray>();

  for (int i = 0; i < visitorCount; i++) {
    JsonObject v = array.add<JsonObject>();

    v["id"] = visitors[i].id;
    v["token"] = visitors[i].token;
    v["name"] = visitors[i].name;
    v["phone"] = visitors[i].phone;
    v["vehicle"] = visitors[i].vehicle;
    v["vehicleType"] = visitors[i].vehicleType;
    v["slot"] = visitors[i].slot;
    v["kind"] = visitors[i].kind;
    v["status"] = visitors[i].status;
    v["createdAt"] = visitors[i].createdAt;
    v["expiresAt"] = visitors[i].expiresAt;
    v["entryAt"] = visitors[i].entryAt;
    v["exitAt"] = visitors[i].exitAt;
  }

  String output;
  serializeJson(doc, output);

  preferences.putString("records", output);
  preferences.putInt("nextID", nextVisitorNumber);
}

void loadVisitors() {
  String saved = preferences.getString("records", "");

  if (saved.length() == 0) return;

  JsonDocument doc;
  DeserializationError error = deserializeJson(doc, saved);

  if (error) {
    Serial.println("Visitor storage could not be read.");
    return;
  }

  JsonArray array = doc["visitors"].as<JsonArray>();

  visitorCount = 0;

  for (JsonObject v : array) {
    if (visitorCount >= MAX_VISITORS) break;

    Visitor &item = visitors[visitorCount++];

    item.id = v["id"] | "";
    item.token = v["token"] | "";
    item.name = v["name"] | "";
    item.phone = v["phone"] | "";
    item.vehicle = v["vehicle"] | "";
    item.vehicleType = v["vehicleType"] | "";
    item.slot = v["slot"] | "";
    item.kind = v["kind"] | "";
    item.status = v["status"] | "";
    item.createdAt = v["createdAt"] | 0UL;
    item.expiresAt = v["expiresAt"] | 0UL;
    item.entryAt = v["entryAt"] | 0UL;
    item.exitAt = v["exitAt"] | 0UL;
  }

  nextVisitorNumber = preferences.getInt("nextID", 1);
}

// ========================================
// JSON RESPONSE HELPERS
// ========================================

void sendError(int code, String message) {
  JsonDocument doc;

  doc["success"] = false;
  doc["message"] = message;

  String output;
  serializeJson(doc, output);

  server.send(code, "application/json", output);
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

  String output;
  serializeJson(doc, output);

  server.send(200, "application/json", output);
}

// ========================================
// PARKING STATUS API
// GET /api/status
// ========================================

void handleStatus() {
  readSensors();

  JsonDocument doc;
  JsonArray slots = doc["slots"].to<JsonArray>();

  int freeCount = 0;
  int occupiedCount = 0;
  int reservedCount = 0;

  for (int i = 0; i < 4; i++) {
    JsonObject s = slots.add<JsonObject>();

    s["name"] = SLOT_NAMES[i];
    s["occupied"] = occupied[i];
    s["reserved"] = isReserved(SLOT_NAMES[i]);

    if (occupied[i]) {
      s["status"] = "Occupied";
      occupiedCount++;
    } else if (isReserved(SLOT_NAMES[i])) {
      s["status"] = "Reserved";
      reservedCount++;
    } else {
      s["status"] = "Available";
      freeCount++;
    }
  }

  doc["available"] = freeCount;
  doc["occupied"] = occupiedCount;
  doc["reserved"] = reservedCount;
  doc["total"] = 4;

  String output;
  serializeJson(doc, output);

  server.send(200, "application/json", output);
}

// ========================================
// CREATE VISITOR
// POST /api/reserve
// POST /api/walkin
// ========================================

void createVisitor(bool reservation) {
  if (visitorCount >= MAX_VISITORS) {
    sendError(507, "Visitor storage is full.");
    return;
  }

  JsonDocument request;

  DeserializationError error =
    deserializeJson(request, server.arg("plain"));

  if (error) {
    sendError(400, "Invalid JSON request.");
    return;
  }

  String name = request["name"] | "";
  String phone = request["phone"] | "";
  String vehicle = request["vehicle"] | "";
  String vehicleType = request["vehicleType"] | "Car";

  name.trim();
  phone.trim();
  vehicle.trim();

  if (name.length() == 0 || vehicle.length() == 0) {
    sendError(400,
      "Name and vehicle registration are required.");
    return;
  }

  String slot = allocateSlot();

  if (slot == "") {
    sendError(409,
      "LOT FULL. No available parking slot.");
    return;
  }

  Visitor &v = visitors[visitorCount++];

  v.id = generateID();
  v.token = generateToken();
  v.name = name;
  v.phone = phone;
  v.vehicle = vehicle;
  v.vehicleType = vehicleType;
  v.slot = slot;
  v.kind = reservation ? "Remote" : "Walk-in";

  v.status = reservation ? "Reserved" : "Awaiting entry";

  v.createdAt = millis();
  v.expiresAt = reservation ? millis() + 120000UL : 0;
  v.entryAt = 0;
  v.exitAt = 0;

  saveVisitors();
  sendVisitor(v);
}

void handleReserve() {
  createVisitor(true);
}

void handleWalkIn() {
  createVisitor(false);
}

// ========================================
// LOOK UP VISITOR
// GET /api/visitor?id=V001
// ========================================

void handleVisitor() {
  String id = server.arg("id");

  for (int i = 0; i < visitorCount; i++) {
    if (visitors[i].id == id) {
      sendVisitor(visitors[i]);
      return;
    }
  }

  sendError(404, "Visitor not found.");
}

// ========================================
// EXPIRE OLD RESERVATIONS
// ========================================

void expireReservations() {
  bool changed = false;

  for (int i = 0; i < visitorCount; i++) {
    Visitor &v = visitors[i];

    if (v.status == "Reserved" &&
        (long)(millis() - v.expiresAt) >= 0) {
      v.status = "Expired";
      changed = true;
    }
  }

  if (changed) saveVisitors();
}

// ========================================
// MAIN VISITOR WEBSITE
// ========================================

void handleRoot() {
  if (!LittleFS.exists("/index.html")) {
    server.send(200, "text/plain",
      "ASTERIX ESP32 is running. Upload index.html to LittleFS.");
    return;
  }

  File file = LittleFS.open("/index.html", "r");

  server.streamFile(file, "text/html");

  file.close();
}

// ========================================
// CAPTIVE PORTAL REDIRECTION
// ========================================

void handleCaptivePortal() {
  String url = "http://" +
    WiFi.softAPIP().toString() + "/";

  server.sendHeader("Location", url, true);
  server.sendHeader("Cache-Control", "no-cache");
  server.send(302, "text/plain", "");
}

// ========================================
// WEB SERVER ROUTES
// ========================================

void setupRoutes() {

  // Main visitor website
  server.on("/", HTTP_GET, handleRoot);

  // Android captive portal detection
  server.on("/generate_204", HTTP_GET, handleCaptivePortal);
  server.on("/gen_204", HTTP_GET, handleCaptivePortal);

  // Apple captive portal detection
  server.on("/hotspot-detect.html", HTTP_GET, handleCaptivePortal);
  server.on("/library/test/success.html",
            HTTP_GET, handleCaptivePortal);

  // Windows captive portal detection
  server.on("/connecttest.txt", HTTP_GET, handleCaptivePortal);
  server.on("/ncsi.txt", HTTP_GET, handleCaptivePortal);

  // Existing ASTERIX APIs
  server.on("/api/status", HTTP_GET, handleStatus);
  server.on("/api/reserve", HTTP_POST, handleReserve);
  server.on("/api/walkin", HTTP_POST, handleWalkIn);
  server.on("/api/visitor", HTTP_GET, handleVisitor);

  // Unknown requests
  server.onNotFound([]() {

    if (server.uri().startsWith("/api/")) {
      sendError(404, "API endpoint not found.");
    } else {
      handleCaptivePortal();
    }

  });

  server.begin();

  Serial.println("ASTERIX web server started.");
}

// ========================================
// SETUP
// ========================================

void setup() {
  Serial.begin(115200);
  delay(1000);

  // Sensor inputs
  for (int i = 0; i < 4; i++) {
    pinMode(IR_PINS[i], INPUT);
  }

  // Persistent storage
  preferences.begin("asterix", false);
  loadVisitors();

  // LittleFS
  if (!LittleFS.begin(true)) {
    Serial.println("LittleFS mount failed!");
  } else {
    Serial.println("LittleFS mounted.");
  }

  // Start Wi-Fi access point
  WiFi.mode(WIFI_AP);

  if (WiFi.softAP(WIFI_NAME, WIFI_PASSWORD)) {

    Serial.println("ASTERIX Wi-Fi started.");

    Serial.print("Network: ");
    Serial.println(WIFI_NAME);

    Serial.print("Address: ");
    Serial.println(WiFi.softAPIP());

    // Start captive portal DNS
    dnsServer.start(
      DNS_PORT,
      "*",
      WiFi.softAPIP()
    );

    Serial.println("ASTERIX captive portal DNS started.");

  } else {
    Serial.println("Wi-Fi startup failed.");
  }

  // Start HTTP routes
  setupRoutes();

  Serial.println("ASTERIX API server ready.");
  Serial.println("Visitor URL: http://192.168.4.1");
}

// ========================================
// LOOP
// ========================================

void loop() {
  dnsServer.processNextRequest();
  server.handleClient();
  expireReservations();
}
