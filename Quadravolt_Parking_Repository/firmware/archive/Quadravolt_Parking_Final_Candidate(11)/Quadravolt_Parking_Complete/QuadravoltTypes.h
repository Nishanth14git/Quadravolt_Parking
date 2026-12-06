#pragma once
#include <Arduino.h>

// Shared types must be visible before Arduino IDE generates .ino prototypes.
enum GateMotion : uint8_t {
  GATE_CLOSED,
  GATE_OPENING,
  GATE_OPEN,
  GATE_CLOSING
};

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
  uint32_t billableMinutes;
  uint32_t feeRupees;
};
