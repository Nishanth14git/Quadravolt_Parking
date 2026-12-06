# Requirement checklist
SIM = passed in PC simulation. WEB = checked in desktop browser. HW = you must test on the board.

| Requirement | Done in | Checked |
|---|---|---|
| 4 slots, filtering, fault, last valid reading | sensors.cpp | SIM, HW |
| Disconnected sensor detection | partial only (see limits) | HW |
| Nearest slot, no double allocation | parking.cpp | SIM |
| Walk-in separate button (GPIO4) | sensors/parking | SIM, HW |
| OLED "PARK AT Px" + gate opens | parking/outputs | SIM, HW |
| Walk-in not shown as Reserved | parking.cpp | SIM |
| Reservation, 32-char token, 2 min expiry | parking.cpp | SIM |
| QR made in browser, token only | index.html | WEB (decoded) |
| Backup PIN, lock after 5 wrong | parking, scanner.html | SIM, WEB |
| Reject invalid / reused / expired | parking.cpp | SIM |
| PARKED, COMPLETED, billing | parking.cpp | SIM |
| Servo 5 degree steps to 90 | gates.cpp | SIM, HW |
| Gate states incl FAULT, auto close | gates.cpp | SIM, HW |
| Exit gate | parking/gates | SIM, HW |
| 74HC595 LEDs, blink, accurate counts | outputs.cpp | SIM (bytes), HW |
| Buzzer, wrong slot / reserved taken | outputs/parking | SIM, HW |
| Wrong parking on website and log | web, admin | SIM, WEB |
| 2D live map | app.js | WEB |
| Visitor, scanner, admin pages | data/ | WEB |
| Admin password, log, CSV | web, storage | SIM, WEB |
| Records survive restart | storage.cpp | SIM |
| Wi-Fi AP, captive portal, LittleFS | web.cpp | HW |
| Compiles in Arduino IDE | - | **NOT CHECKED** |

# Suggestions (not built)
- Physical admin reset button.
- Obstruction sensor under each gate.
- Pull resistors on IR lines for safer disconnect behaviour.
- RTC module for real timestamps (now the admin phone sets the clock at sign-in).
