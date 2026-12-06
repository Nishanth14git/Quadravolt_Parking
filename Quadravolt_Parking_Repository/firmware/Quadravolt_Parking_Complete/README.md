# Quadravolt Parking - read me first

**Status:** logic passed a PC simulation (44 checks, fake hardware). Web pages tested in a desktop browser with sample data.
**NOT compiled with the ESP32 toolchain. NOT tested on a board.** Compile first.

## 1. Fix for "bootloader.bin was unexpected at this time"
This is a **build-script failure** on Windows, not your C++ code. Before compiling, the ESP32 package runs a `cmd /c if exist "...\bootloader.bin" ( ... )` command.
A folder path with brackets, `&` or similar characters (example: `Downloads\project (1)\`) breaks that command.

Do this:
- Put the folder at `C:\QV\Quadravolt_Parking_Complete\` (no spaces, no brackets, no `&`, not in OneDrive).
- Folder name and `.ino` name must match.
- Close Arduino IDE, reopen the `.ino` from the new place.
- Still failing: turn on File > Preferences > verbose output for compile, copy the lines just above the error. Also check your Windows user name for `&` or brackets. Update the esp32 board package.

| Failure | You see | Where to look |
|---|---|---|
| Compile | `file.cpp:line: error:` | code or missing library |
| Build script | `... was unexpected at this time` | folder path, board package |
| Upload | `Failed to connect`, port busy | cable, COM port, hold BOOT |
| LittleFS upload | uploader error, or pages say `Missing in LittleFS` | close Serial Monitor, partition scheme |

## 2. Libraries
Install in Library Manager (recommended versions, not verified here):
- esp32 by Espressif Systems (board package) 3.x
- ESP32Servo 3.x
- Adafruit GFX Library 1.11 or newer
- Adafruit SSD1306 2.5 or newer
- Adafruit BusIO (installs with the above)

WebServer, DNSServer, LittleFS, Wire come with the board package. **ArduinoJson is no longer needed.**

## 3. Board settings
ESP32 Dev Module | CPU 240 MHz | Flash 4MB, QIO, 80 MHz | Partition "Default 4MB with spiffs" | PSRAM disabled | Upload speed 921600 (use 115200 if upload fails)

## 4. Upload
1. Remove servo arms.
2. Open the `.ino`, press Verify, then Upload.
3. LittleFS: install the plugin `arduino-littlefs-upload` (earlephilhower): put its `.vsix` in `C:\Users\<you>\.arduinoIDE\plugins\`, restart IDE.
4. Close Serial Monitor. Press Ctrl+Shift+P, run "Upload LittleFS to Pico/ESP8266/ESP32".
5. The whole `data/` folder goes up. This also **erases saved records and logs**.

Wi-Fi `Quadravolt Wi-Fi` / `CHANGE_ME_WIFI_PASSWORD`
Visitor http://192.168.4.1/ | Scanner /scan | Admin /admin (admin / CHANGE_ME_ADMIN_PASSWORD)

## 5. How it behaves
- **Walk-in:** car at entrance sensor -> press GPIO4 button -> OLED "PARK AT Px" -> gate opens.
- **Booking:** website gives QR and 6-digit PIN (2 minutes). At entrance, scanner phone: photo of QR, or PIN, or token.
- **Why a photo, not live video:** browsers block live camera on plain `http://`.
- **Wrong slot:** buzzer repeats, red LED blinks fast, website warns, admin logs it. Stops when the car leaves. If it stays 60 s, it is billed there.
- **One car enters at a time.** IR sensors cannot tell cars apart.
- **Billing:** starts when slot sensor sees the car, ends when slot is clear for 1 s. Rs 10 per started minute.
- **Exit:** opens once per finished visit when exit sensor sees a car.
- **Restart:** pending bookings expire. Parked cars keep billing; power-off time is not billed (up to 60 s may be lost).

| LED | Meaning |
|---|---|
| Green steady | free |
| Yellow steady | reserved |
| Yellow blinking | walk-in on the way |
| Red slow blink | occupied |
| Red fast blink | wrong car |
| All off | sensor fault |

## 6. Why the code is built this way
- `config.h`: all numbers in one place.
- `millis()` instead of `delay()`: sensors keep working while the gate moves.
- Filtering: a value must stay the same before we believe it.
- One function `slotState()` feeds LEDs, OLED and website, so counts always agree.
- Pages only show data. The ESP32 decides.

## 7. Bugs fixed from your old code
- Exit gate never opened after the last car left its slot.
- Saved records could outgrow NVS storage.
- System stopped taking visitors after 20 records.
- Anyone could read a visitor record by guessing the ID.
- Gate could close on a car after 5 s.
- Live camera scan could not work over http.

## 8. Test steps (record PASS / FAIL)
1. All slots empty: 4 green LEDs, OLED FREE:4.
2. Block each slot sensor: matching LED blinks red. (Wrong LED = wiring map.)
3. Press button with no car at entrance: "NO CAR AT ENTRANCE".
4. Car at entrance + button: OLED slot, servo steps to 90.
5. Park there: admin shows PARKED. Wait 61 s: Rs 20.
6. Remove car, block exit sensor: exit opens.
7. Book online, scan QR photo at entrance: gate opens. Scan again: refused.
8. Book, use PIN. Book, wait 2 min: refused.
9. Park in a wrong slot: buzzer, warning, log entry.
10. Put a car in a reserved slot: alarm.
11. Fill all slots: LOT FULL.
12. Download CSV and log from admin.

## 9. Troubleshooting
- **Slot shows reverse:** set `IR_DETECTED HIGH` in `config.h`.
- **Servo jitters / ESP32 resets:** separate 5 V supply, common ground.
- **Gate FAULT:** clear the gate sensor, admin > Reset gate fault.
- **Buzzer silent or odd:** change `BUZZER_IS_PASSIVE`.
- **OLED blank:** check address 0x3C; SH1106 screens need another library.
- **LEDs wrong:** check IC1 pin 9 -> IC2 pin 14, MR high, OE low.
- **Nearest slot wrong:** edit `SLOT_DISTANCE_CM`. **Map layout wrong:** edit `POS` in `data/app.js`.

## 10. Limits (tell the judges honestly)
- A **disconnected** IR sensor may read as free. Only unstable signals are detected. GPIO34/35 have no pull resistor.
- No obstruction sensor and no gate position feedback.
- IR output must be 3.3 V max.
- Admin login is over plain HTTP: demo network only.
- Rejected scans go to the log, not the visitor table.
