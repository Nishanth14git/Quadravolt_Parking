# ASTERIX Expo requirement map

Primary reference: Team Asterix, Autonomous Systems Expo 2026, Problem Statement 4 — Smart Parking Lot Guide.

## Mandatory project requirements
| Requirement in brief | Evidence in supplied folder | Status supported by evidence |
|---|---|---|
| Sense four slots | Four slot IR inputs in `config.h` | Source present; physical test not verified |
| Red/green status for each slot | Output code and technical chart; firmware includes yellow reserved state | Confirm actual installed LEDs |
| Show free count and nearest slot | Parking logic and status/web output | Simulation claim only; hardware pending |
| Entry gate opens only if a slot is free | Parking/gate interlocks | Hardware pending |
| Show LOT FULL when full | State/UI code should be checked against live board | Not physically verified |
| Update within 1–2 seconds and ignore passing cars | Filtering constants | Must measure physical response |
| Live map on phone webpage | LittleFS web assets | Browser sample-data check stated; live board integration pending |

## Expo-wide ground rules
- Autonomous sensing, decisions and actions; phone/laptop may only give simple commands.
- Moving parts need an immediate power-cut switch; wiring must be secured.
- Draw and implement a state machine with FAILSAFE.
- Live view shows sensor values, current state and decisions.
- Repeat the main task at least 10 times and show genuine results.
- Poster includes block diagram, circuit diagram, state diagram and test results.
- Prepare a two-minute explanation; every member should answer questions.

## Smarter-version features
The brief describes reservation, wrong-slot detection and parking-fee calculation as the smarter version. Treat these as enhancements, not replacements for the mandatory core requirements. The firmware folder contains related code, but describe each feature as demonstrated only after its relevant tests are completed.
