# Hardware and pin reference

This table is transcribed from the supplied `config.h`; it is not proof of the physical wiring.

| Function | ESP32 GPIO | Notes |
|---|---:|---|
| P1 slot IR OUT | 34 | Input only; no internal pull resistors |
| P2 slot IR OUT | 35 | Input only; no internal pull resistors |
| P3 slot IR OUT | 27 | Verify output logic and voltage |
| P4 slot IR OUT | 14 | Verify output logic and voltage |
| Entry IR OUT | 32 | Verify output logic and voltage |
| Exit IR OUT | 33 | Verify output logic and voltage |
| Walk-in pushbutton | 4 | Button to GND; INPUT_PULLUP |
| Entry servo signal | 26 | `config.h` value |
| Exit servo signal | 25 | `config.h` value |
| Buzzer driver input | 13 | Code expects transistor driver |
| OLED SDA / SCL | 21 / 22 | I2C |
| 74HC595 DATA / CLOCK / LATCH | 23 / 18 / 19 | Shift-register interface |

## Important discrepancy
`GPIO_REFERENCE.txt` says Entry servo GPIO25 / Exit GPIO26, but `config.h` and the comment in `gates.cpp` say Entry GPIO26 / Exit GPIO25. The active firmware definitions are in `config.h`; physically inspect the wires and verify before powering servos. Do not assume either mapping is physically correct.

## Electrical cautions
- ESP32 GPIO is 3.3 V logic. Sensor OUT must never exceed 3.3 V.
- GPIO34/35 are input-only and have no internal pull resistors. The supplied README notes that a disconnected sensor may read as free; disconnected-sensor detection is partial.
- Use a suitable regulated servo supply for current demand; join its ground to ESP32 ground. Never power SG90 from 3V3.
- Measure regulator output and polarity before connecting the ESP32. Do not connect raw 18650 cells directly to 3V3.
- The expo ground rules require an immediate power cutoff for moving parts and secured wiring.

## Configured filtering
Sampling interval 25 ms; occupancy threshold 8 samples; free threshold 40 samples; gate IR threshold 4 samples; chatter limit 8 flips in 2 seconds. These are source constants, not measured response-time results.

## Slot distances
`SLOT_DISTANCE_CM` is configured as `{10, 20, 30, 40}` for P1–P4. These are configured values, not verified physical measurements. Measure the actual model and adjust if required.
