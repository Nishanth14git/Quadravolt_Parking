
// Quadravolt: Entry and Exit SG90 barrier control
// Non-blocking movement in 5-degree steps.

#include "Quadravolt.h"
#include <ESP32Servo.h>

Gate entryGate = {"Entry"};
Gate exitGate = {"Exit"};

static Servo entryServo;
static Servo exitServo;

 
// ---------------- GATE STATE ----------------

const char* gateStateName(GateState s) {
  static const char* names[] = {
    "CLOSED",
    "OPENING",
    "OPEN",
    "CLOSING",
    "FAULT"
  };

  return names[(int)s];
}


// ---------------- INITIALIZATION ----------------

void gatesBegin() {

  entryServo.setPeriodHertz(50);
  exitServo.setPeriodHertz(50);

  // Entry GPIO 26, Exit GPIO 25
  entryServo.attach(ENTRY_SERVO_PIN, 500, 2400);
  exitServo.attach(EXIT_SERVO_PIN, 500, 2400);

  entryGate.angle = GATE_CLOSED_ANGLE;
  exitGate.angle = GATE_CLOSED_ANGLE;

  entryServo.write(GATE_CLOSED_ANGLE);
  exitServo.write(GATE_CLOSED_ANGLE);

  entryGate.stepAt = millis();
  exitGate.stepAt = millis();

  if (!entryServo.attached()) {
    entryGate.state = GateState::FAULT;
  }

  if (!exitServo.attached()) {
    exitGate.state = GateState::FAULT;
  }

  Serial.println("Quadravolt Gate System Initialized");
  Serial.print("Entry Servo GPIO: ");
  Serial.println(ENTRY_SERVO_PIN);

  Serial.print("Exit Servo GPIO: ");
  Serial.println(EXIT_SERVO_PIN);
}


// ---------------- SERVO STATUS ----------------

bool gatesAttached(bool entry) {
  return entry
    ? entryServo.attached()
    : exitServo.attached();
}


// ---------------- OPEN GATE REQUEST ----------------

bool openGate(Gate& g) {

  if (g.state != GateState::CLOSED) {
    Serial.print(g.name);
    Serial.println(" gate cannot open: not CLOSED");
    return false;
  }

  g.state = GateState::OPENING;
  g.openedAt = millis();
  g.stepAt = millis();
  g.clearAt = 0;
  g.sawCar = false;
  g.reopens = 0;

  Serial.print(g.name);
  Serial.println(" gate OPENING");

  return true;
}


// ---------------- FAULT RESET ----------------

void resetGateFaults() {

  Gate* gates[2] = {
    &entryGate,
    &exitGate
  };

  for (int i = 0; i < 2; i++) {

    bool car = (i == 0) ? carAtEntry : carAtExit;

    if (
      gates[i]->state == GateState::FAULT &&
      !car &&
      gatesAttached(i == 0)
    ) {

      gates[i]->state = GateState::CLOSING;
      Serial.print(gates[i]->name);
      Serial.println(" gate fault reset");
    }
  }
}


// ---------------- FAULT HANDLING ----------------

static void fault(Gate& g, const char* why) {

  g.state = GateState::FAULT;

  logEvent(
    "GATE_FAULT",
    String(g.name) + ": " + why
  );

  buzz(Tune::FAULT);

  Serial.print(g.name);
  Serial.print(" GATE FAULT: ");
  Serial.println(why);
}


// ---------------- GATE MOVEMENT ----------------

static void updateGate(
  Gate& g,
  Servo& servo,
  bool car
) {

  uint32_t now = millis();

  // Monitor vehicle movement
  if (
    g.state == GateState::OPENING ||
    g.state == GateState::OPEN
  ) {

    if (car) {
      g.sawCar = true;
      g.clearAt = 0;
    }

    else if (g.sawCar && !g.clearAt) {
      g.clearAt = now;
    }
  }


  // Automatic closing conditions
  if (g.state == GateState::OPEN) {

    bool passed =
      g.sawCar &&
      !car &&
      g.clearAt &&
      now - g.clearAt >= GATE_CLEAR_MS;

    bool nobody =
      !g.sawCar &&
      now - g.openedAt >= GATE_NO_CAR_MS;

    bool unsafeLot =
      (&g == &entryGate) &&
      !allSlotsHealthy() &&
      !car;

    if (passed || nobody || unsafeLot) {

      g.state = GateState::CLOSING;

      Serial.print(g.name);
      Serial.println(" gate CLOSING");
    }

    else if (
      car &&
      now - g.openedAt >= GATE_STUCK_MS
    ) {

      fault(g, "car sensor blocked too long");
      return;
    }
  }


  // Safety reopening if vehicle is detected while closing
  else if (
    g.state == GateState::CLOSING &&
    car
  ) {

    if (++g.reopens > GATE_MAX_REOPEN) {
      fault(g, "reopened too many times");
      return;
    }

    g.state = GateState::OPENING;
    g.stepAt = now;

    Serial.print(g.name);
    Serial.println(" gate REOPENING");
  }


  // Only move when opening or closing
  if (
    g.state != GateState::OPENING &&
    g.state != GateState::CLOSING
  ) {
    return;
  }


  // Non-blocking movement
  if (now - g.stepAt < GATE_STEP_MS) {
    return;
  }

  g.stepAt = now;


  if (g.state == GateState::OPENING) {

    g.angle = min(
      g.angle + GATE_STEP_DEG,
      GATE_OPEN_ANGLE
    );

    if (g.angle >= GATE_OPEN_ANGLE) {

      g.angle = GATE_OPEN_ANGLE;
      g.state = GateState::OPEN;
      g.openedAt = now;

      Serial.print(g.name);
      Serial.println(" gate OPEN");
    }
  }

  else if (g.state == GateState::CLOSING) {

    g.angle = max(
      g.angle - GATE_STEP_DEG,
      GATE_CLOSED_ANGLE
    );

    if (g.angle <= GATE_CLOSED_ANGLE) {

      g.angle = GATE_CLOSED_ANGLE;
      g.state = GateState::CLOSED;

      Serial.print(g.name);
      Serial.println(" gate CLOSED");
    }
  }

  servo.write(g.angle);
}


// ---------------- MAIN GATE UPDATE ----------------

void gatesUpdate() {

  updateGate(
    entryGate,
    entryServo,
    carAtEntry
  );

  updateGate(
    exitGate,
    exitServo,
    carAtExit
  );
}
