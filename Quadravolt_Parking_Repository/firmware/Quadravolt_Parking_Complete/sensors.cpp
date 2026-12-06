// Sensor reading, filtering and fault detection.
#include "Quadravolt.h"

Slot slots[4];
bool carAtEntry = false, carAtExit = false;

static uint32_t lastSample = 0;
static uint8_t entryCount = 0, exitCount = 0;
static bool reportedOccupied[4];
static bool haveReported[4];

void sensorsBegin() {
  for (int i = 0; i < 4; i++) {
    pinMode(SLOT_IR_PIN[i], INPUT);
    slots[i].raw = digitalRead(SLOT_IR_PIN[i]) == IR_DETECTED;
    haveReported[i] = false;
  }
  pinMode(ENTRY_IR_PIN, INPUT);
  pinMode(EXIT_IR_PIN, INPUT);
  pinMode(BUTTON_PIN, INPUT_PULLUP);
}

bool allSlotsHealthy() {
  for (int i = 0; i < 4; i++) if (slots[i].health != SensorHealth::HEALTHY) return false;
  return true;
}

// Gate sensors: value changes only after a few equal samples.
static void filterGate(uint8_t pin, bool& value, uint8_t& count) {
  bool raw = digitalRead(pin) == IR_DETECTED;
  if (raw == value) { count = 0; return; }
  if (++count >= SAMPLES_GATE_IR) { value = raw; count = 0; }
}

static void sampleSlot(int i, uint32_t now) {
  Slot& s = slots[i];
  bool raw = digitalRead(SLOT_IR_PIN[i]) == IR_DETECTED;

  if (now - s.windowStart >= CHATTER_WINDOW_MS) { s.windowStart = now; s.flips = 0; }
  if (raw != s.raw) {
    s.raw = raw;
    s.count = 0;
    s.lastFlip = now;
    if (s.flips < 255) s.flips++;
  }
  if (s.flips >= CHATTER_LIMIT && s.health != SensorHealth::FAULTY) {
    s.health = SensorHealth::FAULTY;
    logEvent("SENSOR_FAULT", "P" + String(i + 1) + " signal is unstable");
    buzz(Tune::FAULT);
  }
  if (s.count < 255) s.count++;

  if (s.health == SensorHealth::FAULTY) {
    if (now - s.lastFlip < FAULT_RECOVER_MS) return;
    s.health = SensorHealth::HEALTHY;
    logEvent("SENSOR_OK", "P" + String(i + 1) + " recovered");
  }
  if (s.count < (raw ? SAMPLES_TO_OCCUPY : SAMPLES_TO_FREE)) return;

  s.occupied = raw;
  s.health = SensorHealth::HEALTHY;
  if (!haveReported[i]) {           // first reading after power-on is not an "arrival"
    haveReported[i] = true;
    reportedOccupied[i] = raw;
    return;
  }
  if (raw != reportedOccupied[i]) {
    reportedOccupied[i] = raw;
    if (raw) onSlotOccupied(i); else onSlotFree(i);
  }
}

void sensorsUpdate() {
  uint32_t now = millis();
  if (now - lastSample < SAMPLE_MS) return;
  lastSample = now;
  for (int i = 0; i < 4; i++) sampleSlot(i, now);

  bool exitBefore = carAtExit;
  filterGate(ENTRY_IR_PIN, carAtEntry, entryCount);
  filterGate(EXIT_IR_PIN, carAtExit, exitCount);
  if (carAtExit && !exitBefore) onExitRequest();
}

bool buttonPressed() {
  static bool last = HIGH, stable = HIGH;
  static uint32_t changedAt = 0;
  bool reading = digitalRead(BUTTON_PIN);
  if (reading != last) { last = reading; changedAt = millis(); }
  if (millis() - changedAt >= 45 && reading != stable) {
    stable = reading;
    return stable == LOW;
  }
  return false;
}
