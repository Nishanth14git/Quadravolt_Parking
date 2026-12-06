#pragma once
// Shared variables and function list for all .cpp files.
#include "config.h"
#include "QuadravoltTypes.h"

extern Slot slots[4];
extern bool carAtEntry, carAtExit;
extern Visitor visitors[MAX_VISITORS];
extern uint8_t visitorCount;
extern Gate entryGate, exitGate;
extern Event events[MAX_EVENTS];
extern uint8_t eventCount;
extern uint32_t epochOffset;
extern uint32_t nextNumber;

// sensors.cpp
void sensorsBegin();
void sensorsUpdate();
bool buttonPressed();
bool allSlotsHealthy();

// parking.cpp
SlotState slotState(int i);
const char* slotStateName(SlotState s);
const char* visitorStateName(VisitorState s);
SystemMode systemMode();
int nearestFreeSlot();
int enteringVisitor();
int slotHolder(int slot);
bool alarmActive();
void silenceAlarm();
Result reserveSlot(const String& name, const String& phone, const String& vehicle, const String& type);
Result verifyPass(const String& token, const String& pin);
Result walkIn();
void onSlotOccupied(int slot);
void onSlotFree(int slot);
void onExitRequest();
void parkingUpdate();
uint32_t liveMinutes(const Visitor& v);
uint32_t liveFee(const Visitor& v);

// gates.cpp
void gatesBegin();
void gatesUpdate();
bool openGate(Gate& g);
void resetGateFaults();
bool gatesAttached(bool entry);
const char* gateStateName(GateState s);

// outputs.cpp
void outputsBegin();
void outputsUpdate();
void buzz(Tune t);
void oledMessage(const String& line1, const String& line2, uint32_t ms = 5000);

// storage.cpp
void storageBegin();
void storageSave();
void storageSaveLater();
void storageUpdate();
void logEvent(const char* type, const String& text);
void clearHistory();

// web.cpp
void webBegin();
void webUpdate();
