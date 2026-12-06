# Validation status and limitations

## Verification status stated in the supplied firmware README
The firmware package states it was **not compiled with the ESP32 toolchain and not tested on a physical board**. It also notes that the Arduino IDE compilation checklist is NOT CHECKED and hardware checks are pending.

No physical build validation or completed hardware trial count is claimed here.

## Before claiming expo-ready validation
1. Compile with the intended ESP32 Arduino core and listed libraries.
2. Upload firmware and the entire LittleFS `data/` directory.
3. Verify all five IR sensors and health states.
4. Test all slot indicators/count transitions.
5. Verify nearest-slot selection against measured distances.
6. Test walk-in, reservations, expiry, reused tokens and PIN lockout.
7. Test wrong-slot alerts and reserved-slot conflicts.
8. Verify billing start/stop and fee calculations.
9. Test entry/exit interlocks, timeout and fault recovery.
10. Conduct at least 10 repeatable physical trials and record actual outcomes and response times.

Only report results that were actually observed. Do not present simulated checks as physical trials.

## Limitations stated in supplied README
- Disconnected IR sensor may read as free; disconnected-sensor detection is partial.
- GPIO34/35 have no internal pull resistors.
- No gate obstruction sensor or gate position feedback.
- Admin login is plain HTTP and intended only for a demo network.
- Servo attach status/commanded angle does not prove physical barrier movement.
- One-car-at-a-time logic; IR sensors cannot identify individual vehicles.
- Power-off time is not billed; up to 60 seconds may be lost.
- Pending bookings expire after restart.

## Source-package notes
- Entry servo is GPIO26 and Exit servo is GPIO25, as confirmed by the team and matched by `config.h`, `gates.cpp` and `GPIO_REFERENCE.txt`.
- Root `README.txt` describes an earlier visitor frontend and warns it was not integrated with firmware. The modular firmware README describes a later API and different pages.
- Multiple firmware generations are retained in `firmware/archive/`. The team has confirmed that the modular `Quadravolt_Parking_Complete` package is the exact firmware folder used for the expo project.

## Credentials
Demo Wi-Fi/admin values in source and notes have been replaced with placeholders for this public-ready copy. Set private local credentials before running. Do not commit real passwords.
