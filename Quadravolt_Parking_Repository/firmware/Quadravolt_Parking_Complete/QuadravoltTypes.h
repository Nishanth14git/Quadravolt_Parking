#pragma once
#include <Arduino.h>

enum class SlotState : uint8_t { FREE, OCCUPIED, RESERVED, WALKIN, FAULT };
enum class SensorHealth : uint8_t { STARTING, HEALTHY, FAULTY };
enum class VisitorType : uint8_t { RESERVATION, WALK_IN };
enum class VisitorState : uint8_t {
  RESERVATION_PENDING, READY_FOR_ENTRY, ENTERING, PARKED, COMPLETED, EXPIRED, REJECTED
};
enum class GateState : uint8_t { CLOSED, OPENING, OPEN, CLOSING, FAULT };
enum class SystemMode : uint8_t { NORMAL, SENSOR_FAULT, WRONG_PARKING, GATE_FAULT };
enum class Tune : uint8_t { OK, ERROR, FULL, FAULT };

struct Slot {
  SensorHealth health = SensorHealth::STARTING;
  bool occupied = false;     // last valid filtered reading
  bool raw = false;
  uint8_t count = 0;
  uint8_t flips = 0;
  uint32_t windowStart = 0;
  uint32_t lastFlip = 0;
  bool intruder = false;     // car here that was not sent here
};

struct Visitor {
  String id, token, pin, name, phone, vehicle, vehicleType;
  VisitorType type = VisitorType::WALK_IN;
  VisitorState state = VisitorState::EXPIRED;
  int8_t slot = -1;
  int8_t wrongSlot = -1;     // slot the car is wrongly in right now
  bool hadWrongPark = false; // history flag for admin
  bool exitDone = false;     // exit gate already used
  uint32_t createdAt = 0, stateAt = 0, wrongAt = 0;
  uint32_t entryAt = 0, exitAt = 0;
  uint32_t minutes = 0, fee = 0;
};

struct Gate {
  const char* name;
  GateState state = GateState::CLOSED;
  int angle = 0;
  uint32_t stepAt = 0, openedAt = 0, clearAt = 0;
  bool sawCar = false;
  uint8_t reopens = 0;
  Gate(const char* n) : name(n) {}
};

struct Event { uint32_t epoch, uptime; String type, text; };

// Result of a request: HTTP code plus a message for the user.
struct Result { int code; String message; int visitor; };
