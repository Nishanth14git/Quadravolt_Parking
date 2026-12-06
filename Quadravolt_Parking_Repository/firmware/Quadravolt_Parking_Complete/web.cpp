// Wi-Fi access point, captive portal, pages and JSON API.
#include "Quadravolt.h"
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <LittleFS.h>

static WebServer server(80);
static DNSServer dns;

// ---- tiny JSON helpers (no extra library needed) ---- 
static String q(const String& s) {          // quoted and escaped JSON text
  String o = "\"";
  for (unsigned i = 0; i < s.length(); i++) { 
    char c = s[i];
    if (c == '"' || c == '\\') { o += '\\'; o += c; }
    else if ((uint8_t)c >= 32) o += c;
  }
  return o + "\"";
}
static String num(uint32_t n) { return String((unsigned long)n); }
static const char* tf(bool b) { return b ? "true" : "false"; }

static void sendJson(int code, const String& body) {
  server.sendHeader("Cache-Control", "no-store");
  server.send(code, "application/json", body);
}

static String statusJson() {
  int count[5] = {0, 0, 0, 0, 0};
  String s = "\"slots\":[";
  int e = enteringVisitor();
  for (int i = 0; i < 4; i++) {
    SlotState st = slotState(i);
    count[(int)st]++;
    bool wrong = slots[i].intruder || (e >= 0 && visitors[e].wrongSlot == i);
    s += String(i ? "," : "") + "{\"name\":\"P" + String(i + 1) + "\",\"state\":\"" + slotStateName(st) +
         "\",\"wrong\":" + tf(wrong) + "}";
  }
  const char* modes[] = {"NORMAL", "SENSOR_FAULT", "WRONG_PARKING", "GATE_FAULT"};
  return "{\"success\":true," + s + "],\"free\":" + String(count[0]) + ",\"occupied\":" + String(count[1]) +
         ",\"reserved\":" + String(count[2]) + ",\"walkin\":" + String(count[3]) + ",\"fault\":" + String(count[4]) +
         ",\"mode\":\"" + modes[(int)systemMode()] + "\",\"entryGate\":\"" + gateStateName(entryGate.state) +
         "\",\"exitGate\":\"" + gateStateName(exitGate.state) + "\",\"entryAngle\":" + String(entryGate.angle) +
         ",\"exitAngle\":" + String(exitGate.angle) + ",\"carAtEntry\":" + tf(carAtEntry) +
         ",\"carAtExit\":" + tf(carAtExit) + "}";
}

// Public record of one visitor. Only someone who holds the token gets this.
static String visitorJson(const Visitor& v, bool admin) {
  String s = "{\"success\":true,\"id\":" + q(v.id) + ",\"name\":" + q(v.name) + ",\"vehicle\":" + q(v.vehicle) +
             ",\"vehicleType\":" + q(v.vehicleType) + ",\"slot\":\"P" + String(v.slot + 1) +
             "\",\"type\":\"" + (v.type == VisitorType::WALK_IN ? "WALK_IN" : "RESERVATION") +
             "\",\"state\":\"" + visitorStateName(v.state) + "\",\"wrongSlot\":" +
             (v.wrongSlot >= 0 ? "\"P" + String(v.wrongSlot + 1) + "\"" : String("null")) +
             ",\"hadWrongPark\":" + tf(v.hadWrongPark) + ",\"minutes\":" + num(liveMinutes(v)) +
             ",\"fee\":" + num(liveFee(v));
  if (v.state == VisitorState::RESERVATION_PENDING) {
    uint32_t used = millis() - v.createdAt;
    s += ",\"secondsLeft\":" + num(used < RESERVATION_MS ? (RESERVATION_MS - used) / 1000 : 0);
  }
  if (admin) s += ",\"phone\":" + q(v.phone);
  else s += ",\"token\":" + q(v.token) + ",\"pin\":" + q(v.pin);
  return s + "}";
}

static void sendResult(const Result& r) {
  sendJson(r.code, String("{\"success\":") + tf(r.code == 200) + ",\"message\":" + q(r.message) +
                   (r.code == 200 && r.visitor >= 0
                      ? ",\"slot\":\"P" + String(visitors[r.visitor].slot + 1) + "\",\"id\":" + q(visitors[r.visitor].id)
                      : String("")) + "}");
}

static void handleStatus() { sendJson(200, statusJson()); }

static void handleReserve() {
  Result r = reserveSlot(server.arg("name"), server.arg("phone"), server.arg("vehicle"), server.arg("vehicleType"));
  if (r.code == 200) sendJson(200, visitorJson(visitors[r.visitor], false));
  else sendResult(r);
}

static void handleVisitor() {
  String token = server.arg("token");
  if (token.length() == 32)
    for (int i = 0; i < visitorCount; i++)
      if (visitors[i].token == token) { sendJson(200, visitorJson(visitors[i], false)); return; }
  sendResult({404, "Booking not found.", -1});
}

static void handleVerifyQR() {
  String token = server.arg("token");
  token.trim(); token.toUpperCase();
  if (!token.length()) { sendResult({400, "No token received.", -1}); return; }
  sendResult(verifyPass(token, ""));
}

static void handleVerifyPin() {
  String pin = server.arg("pin");
  pin.trim();
  sendResult(verifyPass("", pin));
}

static bool requireAdmin() {
  if (server.authenticate(ADMIN_USER, ADMIN_PASSWORD)) return true;
  // 401 without a popup: the admin page has its own sign-in boxes.
  sendResult({401, "Admin login required.", -1});
  return false;
}

static void handleAdminData() {
  if (!requireAdmin()) return;
  String s = "{\"success\":true,\"status\":" + statusJson() +
             ",\"entryServo\":" + tf(gatesAttached(true)) + ",\"exitServo\":" + tf(gatesAttached(false)) +
             ",\"visitors\":[";
  uint32_t total = 0;
  for (int i = 0; i < visitorCount; i++) {
    s += String(i ? "," : "") + visitorJson(visitors[i], true);
    total += visitors[i].fee;
  }
  s += "],\"totalFee\":" + num(total) + ",\"events\":[";
  for (int i = 0; i < eventCount; i++)
    s += String(i ? "," : "") + "{\"epoch\":" + num(events[i].epoch) + ",\"uptime\":" + num(events[i].uptime) +
         ",\"type\":" + q(events[i].type) + ",\"text\":" + q(events[i].text) + "}";
  sendJson(200, s + "]}");
}

static String csvCell(String v) {
  if (v.length() && (v[0] == '=' || v[0] == '+' || v[0] == '-' || v[0] == '@')) v = "'" + v;  // no Excel formulas
  v.replace("\"", "\"\"");
  return "\"" + v + "\"";
}

static void handleExport() {
  if (!requireAdmin()) return;
  String csv = "ID,Name,Phone,Vehicle,VehicleType,Slot,Type,State,WrongParking,Minutes,FeeRupees\r\n";
  for (int i = 0; i < visitorCount; i++) {
    const Visitor& v = visitors[i];
    csv += csvCell(v.id) + "," + csvCell(v.name) + "," + csvCell(v.phone) + "," + csvCell(v.vehicle) + "," +
           csvCell(v.vehicleType) + ",P" + String(v.slot + 1) + "," +
           (v.type == VisitorType::WALK_IN ? "WALK_IN" : "RESERVATION") + "," + visitorStateName(v.state) + "," +
           (v.hadWrongPark ? "YES" : "NO") + "," + num(liveMinutes(v)) + "," + num(liveFee(v)) + "\r\n";
  }
  server.sendHeader("Content-Disposition", "attachment; filename=quadravolt_visitors.csv");
  server.send(200, "text/csv", csv);
}

static void handleLogExport() {
  if (!requireAdmin()) return;
  server.sendHeader("Content-Disposition", "attachment; filename=quadravolt_events.tsv");
  File f = LittleFS.open("/events.tsv", "r");
  if (!f) { server.send(200, "text/tab-separated-values", ""); return; }
  server.streamFile(f, "text/tab-separated-values");
  f.close();
}

static void handleAction() {
  if (!requireAdmin()) return;
  String a = server.arg("action");
  if (a == "time") {
    uint32_t epoch = strtoul(server.arg("epoch").c_str(), nullptr, 10);
    if (epoch > 1700000000UL) epochOffset = epoch - millis() / 1000;
  } else if (a == "silence") { silenceAlarm(); logEvent("ADMIN", "Alarm silenced"); }
  else if (a == "resetGates") { resetGateFaults(); logEvent("ADMIN", "Gate reset"); }
  else if (a == "openExit") {
    if (!openGate(exitGate)) { sendResult({409, "Exit gate is not closed.", -1}); return; }
    logEvent("ADMIN", "Exit opened by hand");
  } else if (a == "walkin") { sendResult(walkIn()); return; }
  else if (a == "clear") clearHistory();
  else { sendResult({400, "Unknown action.", -1}); return; }
  sendResult({200, "Done.", -1});
}

static void serveFile(const char* path, const char* type) {
  File f = LittleFS.open(path, "r");
  if (!f) { server.send(404, "text/plain", String("Missing in LittleFS: ") + path); return; }
  server.streamFile(f, type);      // a .gz file is sent as compressed automatically
  f.close();
}

static void toHome() {
  server.sendHeader("Location", String("http://") + WiFi.softAPIP().toString() + "/", true);
  server.send(302, "text/plain", "");
}

void webBegin() {
  IPAddress ip(192, 168, 4, 1), mask(255, 255, 255, 0);
  WiFi.mode(WIFI_AP);
  WiFi.softAPConfig(ip, ip, mask);
  if (WiFi.softAP(WIFI_NAME, WIFI_PASSWORD)) dns.start(53, "*", ip);
  else Serial.println("Wi-Fi AP failed to start.");

  server.on("/", HTTP_GET, []() { serveFile("/index.html", "text/html"); });
  server.on("/admin", HTTP_GET, []() { serveFile("/admin.html", "text/html"); });
  server.on("/scan", HTTP_GET, []() { serveFile("/scanner.html", "text/html"); });
  server.on("/scanner", HTTP_GET, []() { serveFile("/scanner.html", "text/html"); });
  server.on("/app.js", HTTP_GET, []() { serveFile("/app.js", "application/javascript"); });
  server.on("/style.css", HTTP_GET, []() { serveFile("/style.css", "text/css"); });
  server.on("/qrcode.min.js", HTTP_GET, []() { serveFile("/qrcode.min.js", "application/javascript"); });
  server.on("/jsqr.js", HTTP_GET, []() {
    server.sendHeader("Cache-Control", "max-age=86400");
    serveFile("/jsqr.js.gz", "application/javascript");
  });
  server.on("/api/status", HTTP_GET, handleStatus);
  server.on("/api/reserve", HTTP_POST, handleReserve);
  server.on("/api/visitor", HTTP_GET, handleVisitor);
  server.on("/api/verify-qr", HTTP_POST, handleVerifyQR);
  server.on("/api/verify-pin", HTTP_POST, handleVerifyPin);
  server.on("/api/admin/data", HTTP_GET, handleAdminData);
  server.on("/api/admin/export.csv", HTTP_GET, handleExport);
  server.on("/api/admin/events.tsv", HTTP_GET, handleLogExport);
  server.on("/api/admin/action", HTTP_POST, handleAction);   // includes walk-in
  server.onNotFound([]() {
    if (server.uri().startsWith("/api/")) sendResult({404, "API route not found.", -1});
    else toHome();                 // captive portal
  });
  server.begin();
}

void webUpdate() {
  dns.processNextRequest();
  server.handleClient();
}
