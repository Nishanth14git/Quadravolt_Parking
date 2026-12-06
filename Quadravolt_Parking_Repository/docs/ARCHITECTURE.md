# System architecture

Quadravolt Parking is a four-slot miniature parking guide. The ESP32-WROOM-32 owns sensor interpretation, slot allocation, visitor state, gate authorisation and barrier control. The phone/laptop pages request operations and display data; they are not the decision-maker.

## Inputs
- P1–P4 IR sensors: one per parking slot.
- Entry and exit IR sensors.
- Walk-in pushbutton.
- Web requests for reservation, token/QR verification, PIN verification and admin actions.

## ESP32 processing
1. Sample and filter IR inputs and track sensor health.
2. Derive slot states: FREE, OCCUPIED, RESERVED, WALKIN or FAULT.
3. Allocate the nearest eligible slot using configured distances.
4. Validate reservations and entry requests.
5. Detect wrong-slot conditions and calculate parking duration/fees.
6. Run non-blocking entry/exit gate state machines.
7. Persist visitor records and event history.
8. Serve live status and admin endpoints over its Wi-Fi AP.

## Outputs
- Slot LEDs through 74HC595 shift-register outputs.
- OLED display and buzzer.
- SG90 entry and exit barriers.
- Visitor, scanner and admin web pages from LittleFS.

## Source modules
| File | Responsibility |
|---|---|
| `Quadravolt_Parking_Complete.ino` | Setup and cooperative main loop |
| `config.h` | GPIO, timings, thresholds, distances and local settings |
| `QuadravoltTypes.h` | State enums and data structures |
| `sensors.cpp` | Sensor sampling, filtering and health |
| `parking.cpp` | Allocation, reservations, visitor lifecycle and fees |
| `gates.cpp` | Non-blocking barrier control and gate fault handling |
| `outputs.cpp` | LEDs, OLED and buzzer |
| `storage.cpp` | Persistent records and event history |
| `web.cpp` | Wi-Fi AP, HTTP routes and JSON/CSV responses |
| `data/` | LittleFS visitor, scanner and admin assets |

The firmware defines slot, visitor, gate and system states. The supplied technical chart depicts the high-level FSM and four slot trackers; check it against source before updating the diagram.
