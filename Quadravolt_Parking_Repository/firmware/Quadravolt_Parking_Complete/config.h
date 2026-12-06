#pragma once
// All settings you may want to change are in this one file.
#include <Arduino.h>

// ---- Wi-Fi and admin ----
#define WIFI_NAME      "Quadravolt Wi-Fi"
#define WIFI_PASSWORD  "CHANGE_ME_WIFI_PASSWORD"
#define ADMIN_USER     "admin"
#define ADMIN_PASSWORD "CHANGE_ME_ADMIN_PASSWORD"   // change before a public demo

// ---- Pins ----
const uint8_t SLOT_IR_PIN[4] = {34, 35, 27, 14};
const uint8_t ENTRY_IR_PIN = 32, EXIT_IR_PIN = 33, BUTTON_PIN = 4;
const uint8_t ENTRY_SERVO_PIN = 26, EXIT_SERVO_PIN = 25, BUZZER_PIN = 13;
const uint8_t OLED_SDA_PIN = 21, OLED_SCL_PIN = 22, OLED_ADDRESS = 0x3C;
const uint8_t SR_DATA_PIN = 23, SR_CLOCK_PIN = 18, SR_LATCH_PIN = 19;

// ---- Sensors ----
const uint8_t IR_DETECTED = LOW;          // change to HIGH if your module is opposite
const uint32_t SAMPLE_MS = 25;
const uint8_t SAMPLES_TO_OCCUPY = 8;      // 0.2 s stable
const uint8_t SAMPLES_TO_FREE = 40;       // 1 s stable, so a blink does not end billing
const uint8_t SAMPLES_GATE_IR = 4;
const uint8_t CHATTER_LIMIT = 8;          // raw flips inside the window = fault
const uint32_t CHATTER_WINDOW_MS = 2000;
const uint32_t FAULT_RECOVER_MS = 3000;

// ---- Allocation: smaller distance = nearer to the entrance ----
const uint16_t SLOT_DISTANCE_CM[4] = {10, 20, 30, 40};   // measure your model

// ---- Gates ----
const int GATE_CLOSED_ANGLE = 0;
const int GATE_OPEN_ANGLE = 90;
const int GATE_STEP_DEG = 5;
const uint32_t GATE_STEP_MS = 60;         // 90 degrees in about 1.1 s
const uint32_t GATE_NO_CAR_MS = 8000;     // close if no car comes
const uint32_t GATE_CLEAR_MS = 1500;      // close this long after car passes
const uint32_t GATE_STUCK_MS = 30000;     // car sensor blocked too long = FAULT
const uint8_t GATE_MAX_REOPEN = 3;

// ---- Visitors ----
const bool WALKIN_NEEDS_CAR_AT_ENTRY = true;  // button works only with a car at entrance IR
const bool PASS_NEEDS_CAR_AT_ENTRY = true;    // QR / PIN works only with a car at entrance IR
const uint32_t RESERVATION_MS = 120000;       // 2 minutes
const uint32_t ENTERING_TIMEOUT_MS = 60000;   // gate opened, but no car parked
const uint32_t WRONG_SLOT_ACCEPT_MS = 60000;  // car stays in wrong slot: bill it there
const uint32_t FEE_PER_STARTED_MINUTE = 10;
const uint8_t MAX_VISITORS = 30;
const uint8_t PIN_MAX_TRIES = 5;
const uint32_t PIN_LOCK_MS = 60000;
const uint8_t MAX_EVENTS = 50;

// ---- Buzzer ----
const bool BUZZER_IS_PASSIVE = true;      // false for an active buzzer
