// LEDs (74HC595), OLED and buzzer. Nothing here uses delay().
#include "Quadravolt.h"
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

static Adafruit_SSD1306 oled(128, 64, &Wire, -1);
static bool oledOk = false;
static String msg1, msg2;
static uint32_t msgAt = 0, msgMs = 0;
static String lastScreen;

// Buzzer pattern: ON and OFF times in turn, ending with 0.
static const uint16_t TUNE_OK[] = {100, 0};
static const uint16_t TUNE_ERROR[] = {300, 100, 300, 0};
static const uint16_t TUNE_FULL[] = {700, 0};
static const uint16_t TUNE_FAULT[] = {80, 80, 80, 80, 80, 0};
static const uint16_t TUNE_ALARM[] = {250, 150, 250, 600, 0};
static const uint16_t* tune = nullptr;
static uint8_t tuneStep = 0;
static uint32_t tuneAt = 0, toggleAt = 0;
static bool level = false;

static void play(const uint16_t* t) { tune = t; tuneStep = 0; tuneAt = millis(); }

void buzz(Tune t) {
  const uint16_t* all[] = {TUNE_OK, TUNE_ERROR, TUNE_FULL, TUNE_FAULT};
  play(all[(int)t]);
}

static void updateBuzzer() {
  if (!tune && alarmActive()) play(TUNE_ALARM);
  if (tune == TUNE_ALARM && !alarmActive()) tune = nullptr;
  if (tune && millis() - tuneAt >= tune[tuneStep]) {
    tuneAt = millis();
    if (tune[++tuneStep] == 0) tune = nullptr;
  }
  bool on = tune && tuneStep % 2 == 0;
  if (!on) level = false;
  else if (!BUZZER_IS_PASSIVE) level = true;
  else if (micros() - toggleAt >= 250) { toggleAt = micros(); level = !level; }
  digitalWrite(BUZZER_PIN, level ? HIGH : LOW);
}

// 3 bits per slot: bit0 red, bit1 yellow, bit2 green.
static uint8_t ledBits(int slot) {
  uint32_t now = millis();
  bool slow = (now / 500) % 2 == 0;
  bool fast = (now / 150) % 2 == 0;
  int e = enteringVisitor();
  bool wrong = slots[slot].intruder || (e >= 0 && visitors[e].wrongSlot == slot);
  switch (slotState(slot)) {
    case SlotState::FREE:     return 4;
    case SlotState::RESERVED: return 2;
    case SlotState::WALKIN:   return slow ? 2 : 0;               // blinking yellow
    case SlotState::OCCUPIED: return (wrong ? fast : slow) ? 1 : 0;
    default:                  return 0;                          // fault: all off
  }
}

static void updateLeds() {
  static int lastWord = -1;
  uint8_t ic1 = ledBits(0) | (ledBits(2) << 3);   // P1, P3
  uint8_t ic2 = ledBits(1) | (ledBits(3) << 3);   // P2, P4
  int word = (ic2 << 8) | ic1;
  if (word == lastWord) return;
  lastWord = word;
  digitalWrite(SR_LATCH_PIN, LOW);
  shiftOut(SR_DATA_PIN, SR_CLOCK_PIN, MSBFIRST, ic2);
  shiftOut(SR_DATA_PIN, SR_CLOCK_PIN, MSBFIRST, ic1);
  digitalWrite(SR_LATCH_PIN, HIGH);
}

void oledMessage(const String& line1, const String& line2, uint32_t ms) {
  msg1 = line1; msg2 = line2; msgAt = millis(); msgMs = ms;
}

static void updateOled() {
  static uint32_t last = 0;
  if (!oledOk || millis() - last < 200) return;
  last = millis();

  int count[5] = {0, 0, 0, 0, 0};
  String line;
  const char code[] = {'F', 'O', 'R', 'W', '?'};
  for (int i = 0; i < 4; i++) {
    int s = (int)slotState(i);
    count[s]++;
    line += "P" + String(i + 1) + ":" + code[s] + " ";
  }
  String counts = "FREE:" + String(count[0]) + " OCC:" + String(count[1]) +
                  " HELD:" + String(count[2] + count[3]);
  String gates = String("IN:") + gateStateName(entryGate.state) + " OUT:" + gateStateName(exitGate.state);

  String big1, big2;
  if (msgMs && millis() - msgAt < msgMs) { big1 = msg1; big2 = msg2; }
  else if (!allSlotsHealthy()) { big1 = "SENSOR FAULT"; big2 = "GATE CLOSED"; }
  else if (carAtEntry && nearestFreeSlot() < 0) { big1 = "LOT FULL"; }
  else if (carAtEntry) { big1 = "SCAN QR OR"; big2 = "PRESS WALK-IN"; }
  else if (nearestFreeSlot() < 0) { big1 = "LOT FULL"; }
  else { big1 = "WELCOME"; big2 = "RESERVE ONLINE"; }

  String screen = counts + line + gates + big1 + "|" + big2;
  if (screen == lastScreen) return;        // redraw only on change: no flicker
  lastScreen = screen;

  oled.clearDisplay();
  oled.setTextColor(SSD1306_WHITE);
  oled.setTextSize(1);
  oled.setCursor(0, 0);  oled.print("QUADRAVOLT PARKING");
  oled.setCursor(0, 10); oled.print(counts);
  oled.setCursor(0, 20); oled.print(line);
  oled.setCursor(0, 30); oled.print(gates.substring(0, 21));
  oled.drawLine(0, 39, 127, 39, SSD1306_WHITE);
  oled.setTextSize(big1.length() <= 10 ? 2 : 1);
  oled.setCursor(0, 42); oled.print(big1);
  oled.setTextSize(1);
  oled.setCursor(0, 57); oled.print(big2);
  oled.display();
}

void outputsBegin() {
  pinMode(SR_DATA_PIN, OUTPUT);
  pinMode(SR_CLOCK_PIN, OUTPUT);
  pinMode(SR_LATCH_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);
  Wire.begin(OLED_SDA_PIN, OLED_SCL_PIN);
  oledOk = oled.begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS);
  if (!oledOk) Serial.println("OLED not found. Check wiring and address.");
}

void outputsUpdate() {
  updateLeds();
  updateOled();
  updateBuzzer();
}
