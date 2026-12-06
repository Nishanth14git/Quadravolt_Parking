/*
  QUADRAVOLT PARKING - Expo Revision
  ESP32-WROOM-32 | Reservations + entrance walk-in button + OLED + automatic billing

  IMPORTANT:`
  - Servo motion is gradual and bounded by the configured angle limits.
  
  - OLED uses Adafruit SSD1306 + Adafruit GFX libraries (128x64 I2C, address 0x3C).
  - WALK-IN is selected by the physical button at GPIO4 only when entry IR is active.
  - Billing starts/stops automatically from the assigned slot sensor transitions.
  - Verify the 74HC595 IC part number and power/output limits before use.
  - Existing wiring is preserved; pin map below is based on the user's photos.
  - Requires ArduinoJson 7.x, ESP32Servo, Adafruit GFX, Adafruit SSD1306.
  - Walk-in website endpoint is intentionally disabled; physical entrance button only.
*/

#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include <LittleFS.h>
#include <ESP32Servo.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "QuadravoltTypes.h"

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

const uint8_t BUZZER_DRIVER = 13; // BC547A base through 1 kΩ resistor
const uint8_t WALKIN_BUTTON_PIN = 4; // button between GPIO4 and GND (INPUT_PULLUP)
const uint8_t OLED_SDA_PIN = 21;
const uint8_t OLED_SCL_PIN = 22;
#define OLED_WIDTH 128
#define OLED_HEIGHT 64
Adafruit_SSD1306 display(OLED_WIDTH, OLED_HEIGHT, &Wire, -1);
bool oledReady = false;
uint32_t lastOledUpdate = 0;
const uint32_t OLED_UPDATE_MS = 250;
bool entryPromptActive = false;
uint32_t entryPromptStarted = 0;
const uint32_t ENTRY_SELECTION_TIMEOUT_MS = 20000;
bool lastButtonReading = HIGH;
bool stableButtonState = HIGH;
uint32_t buttonDebounceAt = 0;
const uint32_t BUTTON_DEBOUNCE_MS = 45;
int activeEntryVisitor = -1;

// SG90 signal pins. Servos must use a separate regulated 5 V supply.
// The supply ground and ESP32 ground must be common.
const uint8_t ENTRY_SERVO_PIN = 25;
const uint8_t EXIT_SERVO_PIN = 26;
const int ENTRY_CLOSED_ANGLE = 0;
const int ENTRY_OPEN_ANGLE = 70;
const int EXIT_CLOSED_ANGLE = 0;
const int EXIT_OPEN_ANGLE = 70;
const uint32_t SERVO_STEP_INTERVAL_MS = 18; // 1 degree per step
const uint32_t GATE_OPEN_TIMEOUT_MS = 5000;
const uint32_t GATE_CLEAR_HOLD_MS = 350;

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
bool slotKnown[4] = {false, false, false, false}; // UNKNOWN until stable samples arrive
uint8_t sampleCount[4] = {0, 0, 0, 0};
uint32_t unstableSince[4] = {0, 0, 0, 0};
uint32_t lastSensorSample = 0;
const uint32_t SENSOR_UNSTABLE_FAULT_MS = 500;

bool allSlotSensorsKnown() {
  for (int i = 0; i < 4; i++) if (!slotKnown[i]) return false;
  return true;
}

bool anySlotSensorUnknown() {
  return !allSlotSensorsKnown();
}

bool entryDetected = false;
bool exitDetected = false;

Servo entryServo;
Servo exitServo;

GateMotion entryGateMotion = GATE_CLOSED;
GateMotion exitGateMotion = GATE_CLOSED;
int entryGateAngle = ENTRY_CLOSED_ANGLE;
int exitGateAngle = EXIT_CLOSED_ANGLE;
uint32_t entryGateLastStep = 0;
uint32_t exitGateLastStep = 0;
uint32_t entryGateOpenedAt = 0;
uint32_t exitGateOpenedAt = 0;
uint32_t entryClearSince = 0;
uint32_t exitClearSince = 0;
bool entrySawVehicle = false;
bool exitSawVehicle = false;
bool previousSlotKnown[4] = {false, false, false, false};
bool previousSlotOccupied[4] = {false, false, false, false};

// Passive buzzer: non-blocking 2 kHz square-wave tone through BC107B driver.
bool buzzerActive = false;
bool buzzerPinLevel = false;
uint32_t buzzerStopAt = 0;
uint32_t buzzerLastToggleUs = 0;
const uint32_t BUZZER_HALF_PERIOD_US = 250;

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
const uint32_t OCCUPIED_RED_BLINK_MS = 500;
bool occupiedRedPhase = true;


const uint8_t MAX_VISITORS = 20;
const uint32_t FEE_PER_STARTED_MINUTE = 10; // ₹10 per started minute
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
  // Only a visitor who actually booked online is a reservation.
  for (uint8_t i = 0; i < visitorCount; i++) {
    const Visitor &v = visitors[i];
    if (v.slot == slot && isActiveReservation(v)) return true;
  }
  return false;
}

bool slotAllocatedToPendingWalkin(const String& slot) {
  for (uint8_t i = 0; i < visitorCount; i++) {
    const Visitor &v = visitors[i];
    if (v.kind == "WalkIn" && v.slot == slot &&
        (v.status == "ReadyForEntry" || v.status == "AwaitingEntry")) return true;
  }
  return false;
}

bool slotUnavailableForAllocation(const String& slot) {
  return slotReserved(slot) || slotAllocatedToPendingWalkin(slot);
}

bool slotHeldForDisplay(const String& slot) {
  // Yellow means held/allocated; the dashboard distinguishes reservation vs walk-in.
  return slotUnavailableForAllocation(slot);
}

void setOutputBit(uint8_t &bits, uint8_t bit, bool on) {
  if (on) bits |= (1U << bit);
  else bits &= ~(1U << bit);
}

void setSlotLED(uint8_t &registerBits, uint8_t base, bool known, bool isOccupied, bool isReserved) {
  setOutputBit(registerBits, base + LED_RED, false);
  setOutputBit(registerBits, base + LED_YELLOW, false);
  setOutputBit(registerBits, base + LED_GREEN, false);

  if (!known) return; // UNKNOWN: all three indicators OFF
  if (isOccupied) setOutputBit(registerBits, base + LED_RED, occupiedRedPhase);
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
  occupiedRedPhase = ((millis() / OCCUPIED_RED_BLINK_MS) % 2) == 0;
  ic1Bits = 0;
  ic2Bits = 0;

  // IC1: P1 then P3
  setSlotLED(ic1Bits, 0, slotKnown[0], occupied[0], slotHeldForDisplay("P1"));
  setSlotLED(ic1Bits, 3, slotKnown[2], occupied[2], slotHeldForDisplay("P3"));

  // IC2: P2 then P4
  setSlotLED(ic2Bits, 0, slotKnown[1], occupied[1], slotHeldForDisplay("P2"));
  setSlotLED(ic2Bits, 3, slotKnown[3], occupied[3], slotHeldForDisplay("P4"));

  writeShiftRegisters();
}

void drawOLED() {
  if (!oledReady || millis() - lastOledUpdate < OLED_UPDATE_MS) return;
  lastOledUpdate = millis();
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println(F("QUADRAVOLT PARKING"));
  display.drawLine(0, 10, 127, 10, SSD1306_WHITE);

  int freeCount = 0, occCount = 0, resCount = 0, unknownCount = 0;
  for (int i = 0; i < 4; i++) {
    if (!slotKnown[i]) unknownCount++;
    else if (occupied[i]) occCount++;
    else if (slotReserved(SLOT_NAMES[i])) resCount++;
    else if (!slotAllocatedToPendingWalkin(SLOT_NAMES[i])) freeCount++;
  }
  display.setCursor(0, 14);
  display.print(F("FREE:")); display.print(freeCount);
  display.print(F(" OCC:")); display.print(occCount);
  display.print(F(" RSV:")); display.println(resCount);
  display.setCursor(0, 26);
  for (int i = 0; i < 4; i++) {
    display.print(SLOT_NAMES[i]); display.print(':');
    if (!slotKnown[i]) display.print(F("UNK"));
    else if (occupied[i]) display.print(F("OCC"));
    else if (slotReserved(SLOT_NAMES[i])) display.print(F("RSV"));
    else if (slotAllocatedToPendingWalkin(SLOT_NAMES[i])) display.print(F("WALK"));
    else display.print(F("FREE"));
    if (i == 1) display.setCursor(0, 38);
    else if (i == 0) display.print(F("  "));
    else if (i == 2) display.print(F("  "));
  }
  display.drawLine(0, 50, 127, 50, SSD1306_WHITE);
  display.setCursor(0, 54);
  if (unknownCount > 0) display.print(F("SENSOR ERROR - GATE CLOSED"));
  else if (entryPromptActive && activeEntryVisitor < 0 && freeCount == 0) display.print(F("LOT FULL"));
  else if (entryPromptActive && activeEntryVisitor < 0) display.print(F("SCAN QR OR PRESS WALK-IN"));
  else if (activeEntryVisitor >= 0) {
    Visitor &v = visitors[activeEntryVisitor];
    display.print(v.kind == "Reservation" ? F("RESERVED: PARK AT ") : F("WALK-IN: PARK AT "));
    display.print(v.slot);
  } else if (entryDetected) display.print(F("SCAN QR OR PRESS WALK-IN"));
  else display.print(F("WELCOME - RESERVE ONLINE"));
  display.display();
}

int findParkedVisitorForSlot(const String &slot) {
  for (uint8_t i = 0; i < visitorCount; i++) {
    if (visitors[i].slot == slot && visitors[i].status == "Parked") return i;
  }
  return -1;
}

void startParkingForSlot(int slot) {
  if (slot < 0 || slot >= 4) return;
  for (uint8_t i = 0; i < visitorCount; i++) {
    Visitor &v = visitors[i];
    if (v.slot == SLOT_NAMES[slot] &&
        (v.status == "ReadyForEntry" || v.status == "AwaitingEntry")) {
      v.status = "Parked";
      v.entryAt = millis();
      if (activeEntryVisitor == (int)i) activeEntryVisitor = -1;
      saveState();
      beepFor(100);
      return;
    }
  }
}

void completeParkingForSlot(int slot) {
  if (slot < 0 || slot >= 4) return;
  int idx = findParkedVisitorForSlot(SLOT_NAMES[slot]);
  if (idx < 0) return;
  Visitor &v = visitors[idx];
  v.exitAt = millis();
  uint32_t elapsed = v.exitAt - v.entryAt;
  v.billableMinutes = max(1UL, (elapsed + 59999UL) / 60000UL);
  v.feeRupees = v.billableMinutes * FEE_PER_STARTED_MINUTE;
  v.status = "Completed";
  saveState();
  beepFor(180);
}

void handleSlotTransitions() {
  for (int i = 0; i < 4; i++) {
    if (slotKnown[i] && previousSlotKnown[i]) {
      if (!previousSlotOccupied[i] && occupied[i]) startParkingForSlot(i);
      if (previousSlotOccupied[i] && !occupied[i]) completeParkingForSlot(i);
    }
    previousSlotKnown[i] = slotKnown[i];
    previousSlotOccupied[i] = occupied[i];
  }
}

void createWalkinFromButton() {
  if (!entryDetected || !entryPromptActive || activeEntryVisitor >= 0) return;
  if (visitorCount >= MAX_VISITORS) { beepFor(500); return; }
  String slot = allocateSlot();
  if (!slot.length()) { beepFor(700); return; }
  Visitor &v = visitors[visitorCount];
  v.id = generateID(false);
  v.token = "";
  v.name = "Walk-in visitor";
  v.phone = "";
  v.vehicle = "WALK-IN";
  v.vehicleType = "Car";
  v.slot = slot;
  v.kind = "WalkIn";
  v.status = "ReadyForEntry";
  v.createdAt = millis(); v.expiresAt = 0; v.entryAt = 0; v.exitAt = 0;
  v.billableMinutes = 0; v.feeRupees = 0;
  activeEntryVisitor = visitorCount;
  visitorCount++;
  saveState();
  entryPromptActive = false;
  if (allSlotSensorsKnown() && !occupied[slotIndex(slot)]) {
    openEntryGate();
    beepFor(140);
  }
}

void handleWalkinButton() {
  bool reading = digitalRead(WALKIN_BUTTON_PIN);
  if (reading != lastButtonReading) buttonDebounceAt = millis();
  if (millis() - buttonDebounceAt > BUTTON_DEBOUNCE_MS) {
    if (reading != stableButtonState) {
      stableButtonState = reading;
      if (stableButtonState == LOW) createWalkinFromButton();
    }
  }
  lastButtonReading = reading;
}

void handleEntrancePrompt() {
  static bool previousEntryDetected = false;
  if (entryDetected && !previousEntryDetected) {
    entryPromptActive = true;
    entryPromptStarted = millis();
  }
  if (!entryDetected && previousEntryDetected && activeEntryVisitor < 0) {
    entryPromptActive = false;
  }
  if (entryPromptActive && millis() - entryPromptStarted > ENTRY_SELECTION_TIMEOUT_MS) {
    entryPromptActive = false;
    beepFor(250);
  }
  previousEntryDetected = entryDetected;
}

void sampleSensors() {
  uint32_t now = millis();
  if (now - lastSensorSample < SENSOR_SAMPLE_MS) return;
  lastSensorSample = now;

  for (int i = 0; i < 4; i++) {
    bool detected = (digitalRead(SLOT_IR[i]) == DETECTED_STATE);

    if (detected == rawOccupied[i]) {
      if (sampleCount[i] < STABLE_SAMPLES) sampleCount[i]++;
      if (sampleCount[i] >= STABLE_SAMPLES) {
        occupied[i] = rawOccupied[i];
        slotKnown[i] = true;
        unstableSince[i] = 0;
      }
    } else {
      rawOccupied[i] = detected;
      sampleCount[i] = 1;
      if (unstableSince[i] == 0) unstableSince[i] = now;
    }

    // Persistent chatter is treated as UNKNOWN rather than FREE/OCCUPIED.
    if (unstableSince[i] != 0 && now - unstableSince[i] >= SENSOR_UNSTABLE_FAULT_MS) {
      slotKnown[i] = false;
    }
  }

  entryDetected = (digitalRead(ENTRY_IR) == DETECTED_STATE);
  exitDetected = (digitalRead(EXIT_IR) == DETECTED_STATE);
  handleSlotTransitions();
  updateLEDs();
}

// ---------------- Smooth gate motion and passive buzzer ----------------
void beepFor(uint32_t durationMs) {
  buzzerActive = true;
  buzzerStopAt = millis() + durationMs;
  buzzerLastToggleUs = micros();
  buzzerPinLevel = false;
  digitalWrite(BUZZER_DRIVER, LOW);
}

void updateBuzzer() {
  if (!buzzerActive) return;
  if ((int32_t)(millis() - buzzerStopAt) >= 0) {
    buzzerActive = false;
    buzzerPinLevel = false;
    digitalWrite(BUZZER_DRIVER, LOW);
    return;
  }
  uint32_t nowUs = micros();
  if (nowUs - buzzerLastToggleUs >= BUZZER_HALF_PERIOD_US) {
    buzzerLastToggleUs = nowUs;
    buzzerPinLevel = !buzzerPinLevel;
    digitalWrite(BUZZER_DRIVER, buzzerPinLevel ? HIGH : LOW);
  }
}

void openEntryGate() {
  if (!allSlotSensorsKnown()) return; // fail-safe: uncertain lot state = closed gate
  if (entryGateMotion == GATE_OPEN || entryGateMotion == GATE_OPENING) return;
  entryGateMotion = GATE_OPENING;
  entryGateOpenedAt = millis();
  entryClearSince = 0;
  entrySawVehicle = false;
  beepFor(140);
}

void openExitGate() {
  if (!allSlotSensorsKnown()) return;
  bool hasParked = false;
  for (uint8_t i = 0; i < visitorCount; i++) if (visitors[i].status == "Parked") hasParked = true;
  if (!hasParked) return;
  if (exitGateMotion == GATE_OPEN || exitGateMotion == GATE_OPENING) return;
  exitGateMotion = GATE_OPENING;
  exitGateOpenedAt = millis();
  exitClearSince = 0;
  exitSawVehicle = true;
  beepFor(100);
}

void updateOneGate(Servo &servo, GateMotion &motion, int &angle,
                   int closedAngle, int openAngle, uint32_t &lastStep) {
  uint32_t now = millis();
  if (now - lastStep < SERVO_STEP_INTERVAL_MS) return;
  lastStep = now;

  if (motion == GATE_OPENING) {
    if (angle < openAngle) angle++;
    servo.write(angle);
    if (angle >= openAngle) motion = GATE_OPEN;
  } else if (motion == GATE_CLOSING) {
    if (angle > closedAngle) angle--;
    servo.write(angle);
    if (angle <= closedAngle) motion = GATE_CLOSED;
  }
}

void updateGates() {
  // Fail-safe: any uncertain parking-slot sensor closes both gates.
  if (anySlotSensorUnknown()) {
    if (entryGateMotion == GATE_OPEN || entryGateMotion == GATE_OPENING)
      entryGateMotion = GATE_CLOSING;
    if (exitGateMotion == GATE_OPEN || exitGateMotion == GATE_OPENING)
      exitGateMotion = GATE_CLOSING;
  }

  if (entryGateMotion == GATE_OPEN) {
    if (entryDetected) {
      entrySawVehicle = true;
      entryClearSince = 0;
    } else if (entrySawVehicle) {
      if (entryClearSince == 0) entryClearSince = millis();
      if (millis() - entryClearSince >= GATE_CLEAR_HOLD_MS)
        entryGateMotion = GATE_CLOSING;
    }
    if (millis() - entryGateOpenedAt >= GATE_OPEN_TIMEOUT_MS)
      entryGateMotion = GATE_CLOSING;
  }

  if (exitGateMotion == GATE_OPEN) {
    if (exitDetected) {
      exitSawVehicle = true;
      exitClearSince = 0;
    } else if (exitSawVehicle) {
      if (exitClearSince == 0) exitClearSince = millis();
      if (millis() - exitClearSince >= GATE_CLEAR_HOLD_MS)
        exitGateMotion = GATE_CLOSING;
    }
    if (millis() - exitGateOpenedAt >= GATE_OPEN_TIMEOUT_MS)
      exitGateMotion = GATE_CLOSING;
  }

  updateOneGate(entryServo, entryGateMotion, entryGateAngle,
                ENTRY_CLOSED_ANGLE, ENTRY_OPEN_ANGLE, entryGateLastStep);
  updateOneGate(exitServo, exitGateMotion, exitGateAngle,
                EXIT_CLOSED_ANGLE, EXIT_OPEN_ANGLE, exitGateLastStep);
}

void initialiseServos() {
  entryServo.setPeriodHertz(50);
  exitServo.setPeriodHertz(50);
  entryServo.attach(ENTRY_SERVO_PIN, 500, 2400);
  exitServo.attach(EXIT_SERVO_PIN, 500, 2400);
  // Set the model's barrier arms physically to CLOSED before powering up.
  entryGateAngle = ENTRY_CLOSED_ANGLE;
  exitGateAngle = EXIT_CLOSED_ANGLE;
  entryServo.write(entryGateAngle);
  exitServo.write(exitGateAngle);
  entryGateMotion = GATE_CLOSED;
  exitGateMotion = GATE_CLOSED;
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
    o["billableMinutes"] = visitors[i].billableMinutes;
    o["feeRupees"] = visitors[i].feeRupees;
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
    v.billableMinutes = o["billableMinutes"] | 0UL;
    v.feeRupees = o["feeRupees"] | 0UL;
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
  doc["vehicle"] = v.vehicle;
  doc["vehicleType"] = v.vehicleType;
  doc["createdAt"] = v.createdAt;
  doc["expiresAt"] = v.expiresAt;
  uint32_t liveMinutes = v.billableMinutes;
  uint32_t liveFee = v.feeRupees;
  if (v.status == "Parked" && v.entryAt != 0) {
    liveMinutes = max(1UL, (millis() - v.entryAt + 59999UL) / 60000UL);
    liveFee = liveMinutes * FEE_PER_STARTED_MINUTE;
  }
  doc["liveMinutes"] = liveMinutes;
  doc["liveFeeRupees"] = liveFee;
  doc["feePerStartedMinute"] = FEE_PER_STARTED_MINUTE;
  doc["entryAt"] = v.entryAt;
  doc["exitAt"] = v.exitAt;
  sendJson(200, doc);
}

String allocateSlot() {
  sampleSensors();
  if (!allSlotSensorsKnown()) return "";
  for (int p = 0; p < 4; p++) {
    int i = ALLOCATION_PRIORITY[p];
    if (!occupied[i] && !slotUnavailableForAllocation(SLOT_NAMES[i])) return SLOT_NAMES[i];
  }
  return "";
}

void handleStatus() {
  sampleSensors();
  JsonDocument doc;
  JsonArray slots = doc["slots"].to<JsonArray>();
  int freeCount = 0, occCount = 0, resCount = 0, unknownCount = 0;
  for (int i = 0; i < 4; i++) {
    bool reserved = slotReserved(SLOT_NAMES[i]);
    bool walkinAssigned = slotAllocatedToPendingWalkin(SLOT_NAMES[i]);
    JsonObject s = slots.add<JsonObject>();
    s["name"] = SLOT_NAMES[i];
    s["known"] = slotKnown[i];
    s["occupied"] = slotKnown[i] ? occupied[i] : false;
    s["reserved"] = reserved;
    s["walkinAssigned"] = walkinAssigned;
    s["status"] = !slotKnown[i] ? "Unknown" :
                  occupied[i] ? "Occupied" : reserved ? "Reserved" :
                  walkinAssigned ? "Assigned to walk-in" : "Available";
    if (!slotKnown[i]) unknownCount++;
    else if (occupied[i]) occCount++;
    else if (reserved) resCount++;
    else if (!walkinAssigned) freeCount++;
  }
  doc["success"] = true;
  doc["available"] = freeCount;
  doc["occupied"] = occCount;
  doc["reserved"] = resCount;
  doc["unknown"] = unknownCount;
  doc["total"] = 4;
  doc["failsafe"] = unknownCount > 0;
  doc["entryGate"] = entryGateMotion == GATE_OPEN ? "OPEN" :
                     entryGateMotion == GATE_OPENING ? "OPENING" :
                     entryGateMotion == GATE_CLOSING ? "CLOSING" : "CLOSED";
  doc["exitGate"] = exitGateMotion == GATE_OPEN ? "OPEN" :
                    exitGateMotion == GATE_OPENING ? "OPENING" :
                    exitGateMotion == GATE_CLOSING ? "CLOSING" : "CLOSED";
  doc["entryDetected"] = entryDetected;
  doc["exitDetected"] = exitDetected;
  doc["entryServoAttached"] = entryServo.attached();
  doc["exitServoAttached"] = exitServo.attached();
  doc["entryGateAngleCommand"] = entryGateAngle;
  doc["exitGateAngleCommand"] = exitGateAngle;
  doc["activeEntryVisitor"] = activeEntryVisitor >= 0 ? visitors[activeEntryVisitor].id : "";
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
  v.entryAt = 0; v.exitAt = 0; v.billableMinutes = 0; v.feeRupees = 0;
  saveState();
  sendVisitor(v);
}

void handleReserve() { createVisitor(true); }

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
    if (!allSlotSensorsKnown() || !slotKnown[si]) {
      return sendError(503, "FAILSAFE: parking sensor status UNKNOWN. Gate remains closed.");
    }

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
    activeEntryVisitor = (int)i;
    entryPromptActive = false;
    saveState();
    openEntryGate();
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


// ---------------- Admin protection and records ----------------
// Change this password before the expo. Basic Auth is suitable only for
// this isolated demo AP; it is not encrypted over HTTP.
const char* ADMIN_USER = "admin";
const char* ADMIN_PASSWORD = "CHANGE_ME_ADMIN_PASSWORD";
bool requireAdmin() {
  if (server.authenticate(ADMIN_USER, ADMIN_PASSWORD)) return true;
  server.requestAuthentication();
  return false;
}

void handleAdminVisitors() {
  if (!requireAdmin()) return;
  JsonDocument doc;
  doc["success"] = true;
  JsonArray arr = doc["visitors"].to<JsonArray>();
  for (uint8_t i = 0; i < visitorCount; i++) {
    Visitor &v = visitors[i];
    JsonObject o = arr.add<JsonObject>();
    o["id"] = v.id;
    o["name"] = v.name;
    o["vehicle"] = v.vehicle;
    o["slot"] = v.slot;
    o["kind"] = v.kind;
    o["status"] = v.status;
    o["entryAt"] = v.entryAt;
    o["exitAt"] = v.exitAt;
    o["billableMinutes"] = v.billableMinutes;
    o["feeRupees"] = v.feeRupees;
    o["liveMinutes"] = (v.status == "Parked" && v.entryAt) ? max(1UL, (millis() - v.entryAt + 59999UL) / 60000UL) : v.billableMinutes;
    o["liveFeeRupees"] = (v.status == "Parked" && v.entryAt) ? max(1UL, (millis() - v.entryAt + 59999UL) / 60000UL) * FEE_PER_STARTED_MINUTE : v.feeRupees;
  }
  sendJson(200, doc);
}

void handleAdminCSV() {
  if (!requireAdmin()) return;
  String csv = "ID,Name,Phone,Vehicle,VehicleType,Slot,Type,Status,EntryMillis,ExitMillis,BillableMinutes,FeeRupees\r\n";
  auto csvCell = [](const String &value) {
    String q = value; q.replace("\"", "\"\"");
    return String("\"") + q + "\"";
  };
  for (uint8_t i = 0; i < visitorCount; i++) {
    Visitor &v = visitors[i];
    csv += csvCell(v.id) + "," + csvCell(v.name) + "," + csvCell(v.phone) + "," +
           csvCell(v.vehicle) + "," + csvCell(v.vehicleType) + "," + csvCell(v.slot) + "," +
           csvCell(v.kind) + "," + csvCell(v.status) + "," + String(v.entryAt) + "," +
           String(v.exitAt) + "," + String(v.billableMinutes) + "," + String(v.feeRupees) + "\r\n";
  }
  server.sendHeader("Content-Disposition", "attachment; filename=quadravolt_visitors.csv");
  server.send(200, "text/csv", csv);
}

void captivePortalRedirect() {
  server.sendHeader("Cache-Control", "no-cache, no-store, must-revalidate");
  server.sendHeader("Location", String("http://") + WiFi.softAPIP().toString() + "/", true);
  server.send(302, "text/plain", "");
}

void setupRoutes() {
  // Common captive-portal detection URLs used by Android, Apple and Windows.
  server.on("/generate_204", HTTP_GET, captivePortalRedirect);
  server.on("/gen_204", HTTP_GET, captivePortalRedirect);
  server.on("/hotspot-detect.html", HTTP_GET, captivePortalRedirect);
  server.on("/library/test/success.html", HTTP_GET, captivePortalRedirect);
  server.on("/success.txt", HTTP_GET, captivePortalRedirect);
  server.on("/connecttest.txt", HTTP_GET, captivePortalRedirect);
  server.on("/ncsi.txt", HTTP_GET, captivePortalRedirect);

  server.on("/", HTTP_GET, [](){ serveFile("/index.html", "text/html"); });
  server.on("/qrcode.min.js", HTTP_GET, [](){ serveFile("/qrcode.min.js", "application/javascript"); });
  server.on("/scanner", HTTP_GET, [](){ serveFile("/scanner.html", "text/html"); });
  server.on("/scan", HTTP_GET, [](){ serveFile("/scanner.html", "text/html"); });
  server.on("/admin", HTTP_GET, [](){ serveFile("/admin.html", "text/html"); });
  server.on("/api/status", HTTP_GET, handleStatus);
  server.on("/api/reserve", HTTP_POST, handleReserve);
  server.on("/api/visitor", HTTP_GET, handleVisitor);
  server.on("/api/verify-qr", HTTP_POST, handleVerifyQR);
  server.on("/api/admin/visitors", HTTP_GET, handleAdminVisitors);
  server.on("/api/admin/export.csv", HTTP_GET, handleAdminCSV);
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
  pinMode(WALKIN_BUTTON_PIN, INPUT_PULLUP);
  digitalWrite(BUZZER_DRIVER, LOW);
  digitalWrite(SR_CLOCK, LOW);
  digitalWrite(SR_LATCH, HIGH);

  Wire.begin(OLED_SDA_PIN, OLED_SCL_PIN);
  oledReady = display.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  if (oledReady) { display.clearDisplay(); display.setTextColor(SSD1306_WHITE); display.setTextSize(1); display.setCursor(0,0); display.println(F("QUADRAVOLT PARKING")); display.println(F("Starting system...")); display.display(); }
  else Serial.println("OLED not found at I2C address 0x3C; check display type/address/wiring.");

  preferences.begin("quadra", false);
  loadState();

  if (!LittleFS.begin(false)) {
    Serial.println("LittleFS mount failed. Web pages unavailable; filesystem was NOT auto-formatted.");
  } else Serial.println("LittleFS mounted.");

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
  initialiseServos();
  setupRoutes();
  Serial.println("Quadravolt Parking Expo revision ready. OLED, walk-in button, auto billing and sensor failsafe enabled.");
}

void loop() {
  dnsServer.processNextRequest();
  server.handleClient();
  sampleSensors();
  expireReservations();
  handleEntrancePrompt();
  handleWalkinButton();

  // Exit barrier opens only for an active parked session. The assigned slot
  // sensor clearing completes that visitor's automatic billing record.
  if (exitDetected && allSlotSensorsKnown()) openExitGate();

  updateGates();
  updateBuzzer();
  drawOLED();
}
