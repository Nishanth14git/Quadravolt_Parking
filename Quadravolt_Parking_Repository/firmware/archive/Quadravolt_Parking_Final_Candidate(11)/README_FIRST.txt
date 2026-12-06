QUADRAVOLT PARKING — COMPLETE INTEGRATION PACK
Team ASTERIX | ESP32-WROOM-32 | Four-slot prototype

FILES
- Quadravolt_Parking_Complete.ino : ESP32 firmware
- QuadravoltTypes.h : shared type declarations; keep beside the .ino file
- data/index.html : visitor reservation and live pass page
- data/admin.html : admin dashboard, visitor ledger and CSV export
- data/scanner.html : camera QR scanner (where browser BarcodeDetector is supported) plus token-entry fallback
- expo_assets/ : existing Wi-Fi connection poster, if included

LOCAL NETWORK
SSID: Quadravolt Wi-Fi
Password: CHANGE_ME_WIFI_PASSWORD
Visitor: http://192.168.4.1/
Scanner: http://192.168.4.1/scan
Admin: http://192.168.4.1/admin
Admin username: admin
Admin password: CHANGE_ME_ADMIN_PASSWORD

ARDUINO IDE LIBRARIES
- ESP32 board package
- ArduinoJson 7.x
- ESP32Servo
- Adafruit GFX Library
- Adafruit SSD1306

LITTLEFS
Upload the complete data/ folder to the ESP32 LittleFS filesystem. It must contain:
  /index.html
  /admin.html
  /scanner.html

KNOWN GPIO MAP (verify against your actual wiring)
P1..P4 IR: GPIO34, 35, 27, 14
Entry/Exit IR: GPIO32, 33
Walk-in button: GPIO4 to GND (INPUT_PULLUP)
Entry/Exit servo signal: GPIO25, GPIO26
74HC595 DATA/CLOCK/LATCH: GPIO23, GPIO18, GPIO19
Buzzer driver input: GPIO13 through 1k resistor
OLED SDA/SCL: GPIO21, GPIO22 (assumes SSD1306 128x64 at 0x3C)

CURRENT FUNCTIONALITY IN THIS PACK
- Visitor reservations are created by the ESP32, not browser local storage.
- Four-slot status refreshes every 1.5 seconds on the visitor page.
- Visitor pass refreshes from /api/visitor and displays current status, slot, live minutes and live fee.
- Admin refreshes every 2 seconds and shows slot status, visitor records, current/final fee, and CSV export.
- Reservation QR content is an opaque token URL. The scanner page supports camera scanning using the browser's built-in BarcodeDetector where available, and manual token entry as fallback.
- Firmware's OLED displays lot counts, slot states, entrance prompt, and allocated slot.
- Walk-in selection is by the physical GPIO4 button after entrance IR detection; there is no walk-in booking form on the visitor website.
- Firmware billing is ₹10 per started minute and starts when the allocated slot sensor confirms PARKED; it ends when that slot sensor clears.
- The QR verification endpoint validates reservation token and checks slot sensor state before authorising entry.

IMPORTANT LIMITATIONS — READ BEFORE DEMO
1. This is an integration revision based on the existing Stage4 source. It has NOT been compiled or hardware-tested in this environment. Compile first and test one subsystem at a time.
2. The visitor website displays the reservation token and verification URL, but this package does NOT include an offline QR encoder library. To create a scannable personal QR image, add a local QR encoder library to LittleFS and call it from index.html. The scanner camera can read QR codes only on browsers supporting BarcodeDetector; manual token entry remains available.
3. Automatic wrong-slot detection and a durable event-by-event activity journal are NOT implemented in this revision. The admin activity panel lists current visitor records/statuses, not a full timestamped audit trail. Do not present this as completed functionality.
4. The visitor page can show live billing only while the record status is Parked. The time source uses millis(); power loss/reboot interrupts accurate elapsed-time billing.
5. OLED assumes SSD1306 at I2C 0x3C. If your OLED is SH1106 or another address, the driver must be changed.
6. IR sensor output must never exceed 3.3V at ESP32 GPIO. GPIO34/35 are input-only and have no internal pull-ups. Verify output polarity; firmware currently treats LOW as detection.
7. Servo motors require a separate regulated 5V supply with adequate current and common ground. Keep arms removed during initial tests and provide a physical power cutoff.
8. Verify the exact BC547A manufacturer pinout and buzzer rating/polarity before connecting. Never drive the buzzer directly from an ESP32 GPIO.
9. The sensor fault logic can identify startup-unknown/chattering readings, but cannot reliably detect every sensor stuck-high/stuck-low failure.
10. The QR poster, if present, is for joining the Wi-Fi network only; it is not an individual reservation pass.

UPLOAD ORDER
1. Keep Quadravolt_Parking_Complete.ino and QuadravoltTypes.h together in the same sketch folder.
2. Install the listed Arduino libraries and ESP32 board support.
3. Open Quadravolt_Parking_Complete.ino; select ESP32 Dev Module and correct COM port.
3. Compile. If errors occur, stop and share the full error text.
4. Upload firmware with servo arms removed.
5. Upload the data/ folder to LittleFS.
6. Join Quadravolt Wi-Fi and open http://192.168.4.1/.
7. Test sensor status and OLED first; then test walk-in button; then reservation QR/token verification; then gate servos; finally test parking and billing.
8. Keep a manual emergency power cutoff accessible during all servo tests.
