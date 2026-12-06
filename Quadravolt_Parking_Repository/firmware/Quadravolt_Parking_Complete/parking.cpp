// Slot states, allocation, reservations, walk-in, sessions and billing.
#include "Quadravolt.h"
#include <esp_random.h>

Visitor visitors[MAX_VISITORS];
uint8_t visitorCount = 0;
uint32_t nextNumber = 1;

static bool silenced = false;
static uint8_t badPins = 0;
static uint32_t pinLockedAt = 0;
static bool pinLocked = false;

static String slotName(int i) { return "P" + String(i + 1); }

// A visitor "holds" a slot until the car is parked.
static bool isPending(const Visitor& v) {
  return v.state == VisitorState::RESERVATION_PENDING ||
         v.state == VisitorState::READY_FOR_ENTRY || v.state == VisitorState::ENTERING;
}
static bool isActive(const Visitor& v) { return isPending(v) || v.state == VisitorState::PARKED; }

static void setState(Visitor& v, VisitorState s) { v.state = s; v.stateAt = millis(); }

int slotHolder(int slot) {
  for (int i = 0; i < visitorCount; i++)
    if (visitors[i].slot == slot && isActive(visitors[i])) return i;
  return -1;
}

int enteringVisitor() {
  for (int i = 0; i < visitorCount; i++)
    if (visitors[i].state == VisitorState::ENTERING) return i;
  return -1;
}

SlotState slotState(int i) {
  if (slots[i].health != SensorHealth::HEALTHY) return SlotState::FAULT;
  if (slots[i].occupied) return SlotState::OCCUPIED;
  int h = slotHolder(i);
  if (h >= 0 && isPending(visitors[h]))
    return visitors[h].type == VisitorType::WALK_IN ? SlotState::WALKIN : SlotState::RESERVED;
  return SlotState::FREE;   // a PARKED record with an empty sensor is closed by onSlotFree
}

const char* slotStateName(SlotState s) {
  static const char* n[] = {"FREE", "OCCUPIED", "RESERVED", "ALLOCATED_TO_WALKIN", "SENSOR_FAULT"};
  return n[(int)s];
}
const char* visitorStateName(VisitorState s) {
  static const char* n[] = {"RESERVATION_PENDING", "READY_FOR_ENTRY", "ENTERING", "PARKED",
                            "COMPLETED", "EXPIRED", "REJECTED"};
  return n[(int)s];
}

int nearestFreeSlot() {
  int best = -1;
  for (int i = 0; i < 4; i++) {
    if (slotState(i) != SlotState::FREE || slotHolder(i) >= 0) continue;
    if (best < 0 || SLOT_DISTANCE_CM[i] < SLOT_DISTANCE_CM[best]) best = i;
  }
  return best;
}

bool alarmActive() {
  if (silenced) return false;
  for (int i = 0; i < 4; i++) if (slots[i].intruder) return true;
  int e = enteringVisitor();
  return e >= 0 && visitors[e].wrongSlot >= 0;
}
void silenceAlarm() { silenced = true; }

SystemMode systemMode() {
  if (entryGate.state == GateState::FAULT || exitGate.state == GateState::FAULT) return SystemMode::GATE_FAULT;
  if (!allSlotsHealthy()) return SystemMode::SENSOR_FAULT;
  int e = enteringVisitor();
  if (e >= 0 && visitors[e].wrongSlot >= 0) return SystemMode::WRONG_PARKING;
  for (int i = 0; i < 4; i++) if (slots[i].intruder) return SystemMode::WRONG_PARKING;
  return SystemMode::NORMAL;
}

uint32_t liveMinutes(const Visitor& v) {
  if (v.state != VisitorState::PARKED) return v.minutes;
  uint32_t ms = millis() - v.entryAt;             // safe across millis() rollover
  uint32_t m = ms / 60000UL + (ms % 60000UL ? 1 : 0);
  return m ? m : 1;
}
uint32_t liveFee(const Visitor& v) {
  return v.state == VisitorState::PARKED ? liveMinutes(v) * FEE_PER_STARTED_MINUTE : v.fee;
}

// Returns an empty record. Old finished records are reused when full.
static int newRecord() {
  if (visitorCount < MAX_VISITORS) return visitorCount++;
  int oldest = -1;
  for (int i = 0; i < visitorCount; i++) {
    const Visitor& v = visitors[i];
    if (isActive(v) || (v.state == VisitorState::COMPLETED && !v.exitDone)) continue;
    if (oldest < 0 || v.createdAt < visitors[oldest].createdAt) oldest = i;
  }
  return oldest;
}

static String randomToken() {
  char t[33];
  for (int i = 0; i < 4; i++) snprintf(t + i * 8, 9, "%08lX", (unsigned long)esp_random());
  return String(t);
}

static String randomPin() {
  while (true) {
    String pin = String((unsigned long)(100000 + esp_random() % 900000));
    bool used = false;
    for (int i = 0; i < visitorCount; i++)
      if (visitors[i].pin == pin && isActive(visitors[i])) used = true;
    if (!used) return pin;
  }
}

// Remove characters that would break storage or the CSV file.
static String clean(String s, unsigned maxLen) {
  String out;
  for (unsigned i = 0; i < s.length() && out.length() < maxLen; i++)
    if ((uint8_t)s[i] >= 32 && s[i] != 127) out += s[i];
  out.trim();
  return out;
}

Result reserveSlot(const String& rawName, const String& rawPhone, const String& rawVehicle, const String& rawType) {
  String name = clean(rawName, 40), phone = clean(rawPhone, 16);
  String vehicle = clean(rawVehicle, 16), type = clean(rawType, 8);
  vehicle.toUpperCase();
  if (name.length() < 2) return {400, "Enter your name.", -1};
  int digits = 0;
  for (unsigned i = 0; i < phone.length(); i++) {
    char c = phone[i];
    if (c >= '0' && c <= '9') digits++;
    else if (c != '+' && c != ' ' && c != '-') return {400, "Phone number has invalid characters.", -1};
  }
  if (digits < 10 || digits > 13) return {400, "Phone number needs 10 to 13 digits.", -1};
  if (vehicle.length() < 4) return {400, "Enter the vehicle registration number.", -1};
  if (type != "Car" && type != "Bike" && type != "Other") return {400, "Vehicle type must be Car, Bike or Other.", -1};
  for (int i = 0; i < visitorCount; i++)
    if (visitors[i].vehicle == vehicle && isActive(visitors[i]))
      return {409, "This vehicle already has an active booking.", -1};

  int slot = nearestFreeSlot();
  if (slot < 0) {
    buzz(Tune::FULL);
    oledMessage("LOT FULL", "NO SAFE SLOT");
    return {409, "LOT FULL. No safe slot is available.", -1};
  }
  int n = newRecord();
  if (n < 0) return {507, "Record memory is full.", -1};
  String pin = randomPin(), token = randomToken();
  Visitor v;
  v.id = "R-" + String((unsigned long)nextNumber++);
  v.token = token; v.pin = pin;
  v.name = name; v.phone = phone; v.vehicle = vehicle; v.vehicleType = type;
  v.type = VisitorType::RESERVATION;
  v.slot = slot;
  v.createdAt = millis();
  setState(v, VisitorState::RESERVATION_PENDING);
  visitors[n] = v;
  logEvent("RESERVED", v.id + " " + vehicle + " got " + slotName(slot));
  buzz(Tune::OK);
  oledMessage("RESERVED", "SLOT " + slotName(slot));
  storageSave();
  return {200, "Reserved " + slotName(slot) + ". Valid for 2 minutes.", n};
}

// Common safety checks before the entry gate may open.
static Result entrySafety(int slot) {
  if (!allSlotsHealthy()) return {503, "A parking sensor is faulty. Gate stays closed.", -1};
  if (entryGate.state == GateState::FAULT) return {503, "Entry gate fault. Ask the attendant.", -1};
  if (enteringVisitor() >= 0) return {409, "Another car is entering. Please wait.", -1};
  if (entryGate.state != GateState::CLOSED) return {409, "Gate is busy. Please wait.", -1};
  if (slot >= 0 && slots[slot].occupied)
    return {409, "Your slot " + slotName(slot) + " is taken by another car. Gate stays closed.", -1};
  return {200, "OK", -1};
}

static Result admit(int n) {
  Visitor& v = visitors[n];
  setState(v, VisitorState::READY_FOR_ENTRY);
  if (!openGate(entryGate)) return {503, "Gate could not open.", n};
  setState(v, VisitorState::ENTERING);
  silenced = false;
  buzz(Tune::OK);
  oledMessage("PARK AT " + slotName(v.slot), v.type == VisitorType::WALK_IN ? "WALK-IN" : "PASS ACCEPTED", 8000);
  logEvent("ENTRY_OPEN", v.id + " go to " + slotName(v.slot));
  storageSave();
  return {200, "ENTRY AUTHORISED. Park at " + slotName(v.slot) + ".", n};
}

static Result reject(int code, const String& why, int n = -1) {
  buzz(Tune::ERROR);
  oledMessage("REJECTED", why.substring(0, 21));
  logEvent("REJECTED", why);
  return {code, why, n};
}

Result verifyPass(const String& token, const String& pin) {
  bool usePin = token.length() == 0;
  if (usePin) {
    if (pinLocked && millis() - pinLockedAt < PIN_LOCK_MS)
      return {429, "Too many wrong PINs. Wait 1 minute.", -1};
    if (pinLocked) { pinLocked = false; badPins = 0; }
    if (pin.length() != 6) return reject(400, "PIN must be 6 digits.");
  } else {
    if (token.length() != 32) return reject(400, "Malformed QR token.");
    for (int i = 0; i < 32; i++)
      if (!isxdigit((unsigned char)token[i])) return reject(400, "Malformed QR token.");
  }

  int n = -1;
  for (int i = visitorCount - 1; i >= 0; i--) {
    const Visitor& v = visitors[i];
    bool match = usePin ? v.pin == pin : v.token == token;
    if (!match) continue;
    if (n < 0 || isActive(v)) n = i;
    if (isActive(v)) break;
  }
  if (n < 0) {
    if (usePin && ++badPins >= PIN_MAX_TRIES) { pinLocked = true; pinLockedAt = millis(); }
    return reject(404, usePin ? "PIN not recognised." : "QR not recognised.");
  }
  if (usePin) badPins = 0;

  Visitor& v = visitors[n];
  if (v.type != VisitorType::RESERVATION) return reject(403, "Not a reservation pass.", n);
  if (v.state == VisitorState::EXPIRED) return reject(410, "Reservation expired.", n);
  if (v.state != VisitorState::RESERVATION_PENDING) return reject(409, "This pass was already used.", n);
  if (millis() - v.createdAt >= RESERVATION_MS) {
    setState(v, VisitorState::EXPIRED);
    storageSave();
    return reject(410, "Reservation expired.", n);
  }
  if (PASS_NEEDS_CAR_AT_ENTRY && !carAtEntry)
    return {409, "No car at the entrance sensor. Drive up and try again.", n};
  Result safe = entrySafety(v.slot);
  if (safe.code != 200) return reject(safe.code, safe.message, n);
  return admit(n);
}

Result walkIn() {
  if (WALKIN_NEEDS_CAR_AT_ENTRY && !carAtEntry) {
    oledMessage("NO CAR AT", "ENTRANCE");
    buzz(Tune::ERROR);
    return {409, "No car at the entrance.", -1};
  }
  Result safe = entrySafety(-1);
  if (safe.code != 200) {
    oledMessage("PLEASE WAIT", safe.message.substring(0, 21));
    buzz(Tune::ERROR);
    return safe;
  }
  int slot = nearestFreeSlot();
  if (slot < 0) {
    oledMessage("LOT FULL", "NO SAFE SLOT");
    buzz(Tune::FULL);
    logEvent("LOT_FULL", "Walk-in refused");
    return {409, "LOT FULL.", -1};
  }
  int n = newRecord();
  if (n < 0) return {507, "Record memory is full.", -1};
  Visitor v;
  v.id = "W-" + String((unsigned long)nextNumber++);
  v.name = "Walk-in"; v.vehicle = "WALK-IN"; v.vehicleType = "Car";
  v.type = VisitorType::WALK_IN;
  v.slot = slot;
  v.createdAt = millis();
  visitors[n] = v;
  return admit(n);
}

static void startParking(Visitor& v, uint32_t since) {
  setState(v, VisitorState::PARKED);
  v.entryAt = since;
  v.wrongSlot = -1;
  logEvent("PARKED", v.id + " in " + slotName(v.slot));
  storageSave();
}

void onSlotOccupied(int slot) {
  silenced = false;
  int e = enteringVisitor();
  if (e >= 0 && visitors[e].slot == slot) {
    startParking(visitors[e], millis());
    buzz(Tune::OK);
    oledMessage("PARKED " + slotName(slot), "THANK YOU");
    return;
  }
  slots[slot].intruder = true;
  if (e >= 0) {                       // the entering car went to the wrong place
    Visitor& v = visitors[e];
    v.wrongSlot = slot;
    v.wrongAt = millis();
    v.hadWrongPark = true;
    logEvent("WRONG_SLOT", v.id + " parked in " + slotName(slot) + " instead of " + slotName(v.slot));
    oledMessage("WRONG SLOT", "GO TO " + slotName(v.slot), 8000);
    storageSave();
    return;
  }
  int h = slotHolder(slot);
  if (h >= 0 && isPending(visitors[h]))
    logEvent("RESERVED_TAKEN", "Unknown car in reserved " + slotName(slot) + " (" + visitors[h].id + ")");
  else
    logEvent("UNAUTHORISED", "Car in " + slotName(slot) + " without entry");
  oledMessage("WRONG PARKING", "SLOT " + slotName(slot), 8000);
}

void onSlotFree(int slot) {
  slots[slot].intruder = false;
  for (int i = 0; i < visitorCount; i++) {
    Visitor& v = visitors[i];
    if (v.state == VisitorState::ENTERING && v.wrongSlot == slot) {
      v.wrongSlot = -1;
      logEvent("WRONG_CLEARED", v.id + " left " + slotName(slot));
      v.stateAt = millis();           // give time to reach the right slot
    }
    if (v.state == VisitorState::PARKED && v.slot == slot) {
      v.minutes = liveMinutes(v);
      v.fee = v.minutes * FEE_PER_STARTED_MINUTE;
      v.exitAt = millis();
      setState(v, VisitorState::COMPLETED);
      logEvent("COMPLETED", v.id + " left " + slotName(slot) + ", fee Rs " + String((unsigned long)v.fee));
      oledMessage("FEE Rs " + String((unsigned long)v.fee), "GO TO EXIT", 8000);
      buzz(Tune::OK);
      storageSave();
      if (carAtExit) onExitRequest();
    }
  }
}

void onExitRequest() {
  if (exitGate.state != GateState::CLOSED) return;
  int n = -1;                         // oldest finished visitor still inside
  for (int i = 0; i < visitorCount; i++) {
    const Visitor& v = visitors[i];
    if (v.state != VisitorState::COMPLETED || v.exitDone) continue;
    if (n < 0 || millis() - v.exitAt > millis() - visitors[n].exitAt) n = i;
  }
  if (n < 0) { oledMessage("EXIT DENIED", "NO FINISHED VISIT"); logEvent("EXIT_DENIED", "No finished session"); return; }
  if (!allSlotsHealthy()) { oledMessage("SENSOR FAULT", "ASK ATTENDANT"); return; }
  if (!openGate(exitGate)) return;
  visitors[n].exitDone = true;
  logEvent("EXIT_OPEN", visitors[n].id + " fee Rs " + String((unsigned long)visitors[n].fee));
  storageSave();
}

// Wrong-slot car did not move: accept it there and fix any booking it displaced.
static void acceptWrongSlot(Visitor& v) {
  int8_t taken = v.wrongSlot, original = v.slot;
  for (int i = 0; i < visitorCount; i++) {
    Visitor& other = visitors[i];
    if (&other != &v && other.slot == taken && isPending(other)) {
      other.slot = original;
      logEvent("REASSIGNED", other.id + " moved to " + slotName(original));
    }
  }
  v.slot = taken;
  slots[taken].intruder = false;
  logEvent("WRONG_ACCEPTED", v.id + " now billed in " + slotName(taken));
  startParking(v, v.wrongAt);
}

void parkingUpdate() {
  uint32_t now = millis();
  for (int i = 0; i < visitorCount; i++) {
    Visitor& v = visitors[i];
    if (v.state == VisitorState::RESERVATION_PENDING && now - v.createdAt >= RESERVATION_MS) {
      setState(v, VisitorState::EXPIRED);
      logEvent("EXPIRED", v.id + " reservation expired");
      storageSave();
    } else if (v.state == VisitorState::ENTERING) {
      if (v.wrongSlot >= 0) {
        if (now - v.wrongAt >= WRONG_SLOT_ACCEPT_MS) acceptWrongSlot(v);
      } else if (now - v.stateAt >= ENTERING_TIMEOUT_MS) {
        setState(v, VisitorState::EXPIRED);
        logEvent("ENTRY_TIMEOUT", v.id + " did not park");
        storageSave();
      }
    }
  }
}
