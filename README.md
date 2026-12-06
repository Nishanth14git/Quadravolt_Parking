# QUADRAVOLT — Smart Parking Lot Guide

**Team ASTERIX | Autonomous Systems Expo 2026**  
**Recognition:** Track Winner — Smart Parking Lot Guide  
**Controller:** ESP32-WROOM-32

QUADRAVOLT is a four-slot smart parking management prototype. The ESP32 reads parking and gate sensors, manages slot allocation and barrier logic, and hosts a live visitor/admin web interface over Wi-Fi.

> **Project source and documentation:** The complete project is currently organized inside [Quadravolt_Parking_Repository/](Quadravolt_Parking_Repository/). Start with its [project README](Quadravolt_Parking_Repository/README.md).

## Quick links

- [Project overview and setup](Quadravolt_Parking_Repository/README.md)
- [Firmware — confirmed expo version](Quadravolt_Parking_Repository/firmware/Quadravolt_Parking_Complete/)
- [Hardware and GPIO pinout](Quadravolt_Parking_Repository/docs/HARDWARE_AND_PINOUT.md)
- [System architecture](Quadravolt_Parking_Repository/docs/ARCHITECTURE.md)
- [Expo requirements mapping](Quadravolt_Parking_Repository/docs/EXPO_REQUIREMENTS.md)
- [Validation status and known limitations](Quadravolt_Parking_Repository/docs/VALIDATION_AND_LIMITATIONS.md)
- [Changelog](Quadravolt_Parking_Repository/CHANGELOG.md)

## Confirmed servo pin mapping

| Barrier | ESP32 GPIO |
|---|---:|
| Entry servo | GPIO26 |
| Exit servo | GPIO25 |

## Important verification note

The firmware documentation states that the modular firmware has not been compiled with the ESP32 toolchain or tested on a physical board. Do not treat source review or simulated checks as hardware validation. Record actual compile, upload and physical test results before claiming them.

This repository is an educational prototype and is not a certified commercial parking-control system.