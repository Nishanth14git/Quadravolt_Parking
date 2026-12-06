# Quadravolt Parking

**Team:** QUADRAVOLT  
**Event:** Team ASTERIX — Autonomous Systems Expo 2026  
**Problem:** Smart Parking Lot Guide  
**Controller:** ESP32-WROOM-32

Quadravolt Parking is a four-slot miniature parking-management prototype. The ESP32 reads slot and gate IR sensors, determines slot availability locally, recommends a free slot using configured distances, controls entry/exit barriers, and serves visitor/admin web pages over its Wi-Fi access point.

> **Verification status:** The supplied modular firmware README reports a PC simulation (44 checks, fake hardware) and desktop-browser checks using sample data. It explicitly says the firmware was **not compiled with the ESP32 toolchain and not tested on a physical board**. Do not describe those checks as physical validation.

## Repository structure
- `firmware/Quadravolt_Parking_Complete/` — primary modular firmware package and LittleFS web assets. The team has confirmed this is the exact firmware folder used for the expo project.
- `firmware/archive/` — previous stages, candidate snapshots and backup, retained for traceability.
- `docs/` — architecture, hardware/pin reference, expo requirement map, evidence and validation limitations.
- `assets/` — supplied project photos and technical chart.

## Read in this order
1. `firmware/Quadravolt_Parking_Complete/README.md`
2. `docs/ARCHITECTURE.md`
3. `docs/HARDWARE_AND_PINOUT.md`
4. `docs/EXPO_REQUIREMENTS.md`
5. `docs/VALIDATION_AND_LIMITATIONS.md`

## Core requirements from the expo brief
Four slot sensors; red/green slot indication; free-slot count and nearest-slot recommendation; entry gate held closed when full; 1–2 second updates without false occupancy from passing cars; live phone web map. Expo-wide rules also require autonomous decisions, an immediate power cutoff for moving parts, a FAILSAFE state machine, a live view, at least 10 repeatable trials and a poster with block/circuit/state diagrams and genuine results.

## Important cautions
- The pin reference file conflicts with `config.h` on entry/exit servo GPIOs. Check the actual wiring before powering servos.
- Sensor outputs to ESP32 GPIO must be 3.3 V maximum. GPIO34/35 have no internal pull resistors.
- Use a regulated servo supply suitable for current demand and common ground.
- Admin login is plain HTTP; this is a controlled demo-network prototype, not a secure production system.
- Demo credentials have been replaced with placeholders in this copy. Configure private credentials locally; never commit them.

## Recognition and team
**Award:** Track Winner — Smart Parking Lot Guide track, Team ASTERIX Autonomous Systems Expo 2026. This wording is based on the team's confirmation. The supplied award photograph is included in `assets/photos/`.

This is an educational prototype, not a certified parking-control product.
