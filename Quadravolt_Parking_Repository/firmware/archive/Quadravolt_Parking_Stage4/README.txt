QUADRAVOLT PARKING — FINAL EXPO PACKAGE (STAGE 4)
Team ASTERIX | Autonomous Systems Expo 2026

CONTENTS
- Quadravolt_Parking_Stage4.ino : updated ESP32 firmware source
- data/index.html               : visitor website
- data/scanner.html             : QR-token verification page
- data/admin.html               : admin dashboard
- expo_assets/                  : combined Wi-Fi QR poster

NETWORK
SSID: Quadravolt Wi-Fi
Password: CHANGE_ME_WIFI_PASSWORD
Visitor: http://192.168.4.1/
Scanner: http://192.168.4.1/scan
Admin:   http://192.168.4.1/admin

ADMIN LOGIN
Username: admin
Password: CHANGE_ME_ADMIN_PASSWORD
Change this password before public expo use.

NEW FIRMWARE FEATURES
1. Smooth servo movement:
   - Entry servo GPIO25 and exit servo GPIO26.
   - Moves one degree per 18 ms instead of jumping directly between positions.
   - Default travel is 0 to 70 degrees; adjust only after testing the physical gate.
   - Entry gate opens after a valid reservation QR is accepted and the assigned
     slot is confirmed clear.
   - Entry gate closes after the entry sensor detects and clears a vehicle, or
     after the 5-second timeout.
   - Exit gate opens when the exit sensor detects a vehicle and closes after
     the sensor clears, or after the timeout.
2. Passive buzzer:
   - GPIO13 generates a 2 kHz tone through the BC107B transistor driver.
   - Use a 1 kΩ base resistor between GPIO13 and transistor base.
   - Confirm the exact BC107B lead identification from its datasheet before wiring.
   - Buzzer positive must connect to the buzzer's specified rated supply.
   - Transistor emitter/ground and ESP32 ground must share common ground.
   - Do not connect the passive buzzer directly to GPIO13.
3. Sensor UNKNOWN failsafe:
   - Each slot starts UNKNOWN until four stable readings are received.
   - Persistent signal instability for 500 ms marks that slot UNKNOWN.
   - UNKNOWN is shown by API status; its three slot LEDs are all OFF.
   - If any slot is UNKNOWN, new allocation is blocked and both gates are driven
     toward CLOSED.
   - UNKNOWN is not counted as available or occupied.

IMPORTANT SENSOR LIMITATION
A simple digital IR module does not provide a dedicated self-diagnostic output.
Firmware can detect startup-not-yet-stable readings and persistent signal
chatter, but a disconnected wire that settles at a valid logic level can still
look like a normal empty/occupied reading. For stronger wire-break detection,
the sensor interface needs hardware line supervision or a suitable diagnostic
sensor. Do not claim complete detection of every possible sensor failure.

HARDWARE / POWER
- SG90 servos must use a separate regulated 5 V supply with adequate current
  capacity. Do not power both servos from the ESP32 5 V pin.
- Join the servo supply GND to ESP32 GND.
- Keep 3.3 V logic separate from the regulated 5 V servo rail.
- Set both barrier arms physically to the CLOSED position before powering.
- First test servo movement with barrier arms removed; confirm direction and
  mechanical clearance before attaching the arms.
- Keep hands clear of moving linkages and provide a physical power cutoff.
- The BC107B metal-can package pinout must be confirmed from the exact device
  datasheet; do not copy BC547 lead order.
- Verify buzzer rated voltage before connecting its positive terminal.
- GPIO34 and GPIO35 are input-only and have no internal pull-up/pull-down.
  Ensure the IR modules provide defined logic outputs; avoid floating inputs.

ARDUINO IDE
1. Install ESP32 board support.
2. Install ArduinoJson 7.x.
3. Install the ESP32Servo library (Library Manager: search ESP32Servo).
4. Open Quadravolt_Parking_Stage4.ino.
5. Select the correct ESP32 board and COM port; upload firmware.
6. Upload the complete data/ folder with the LittleFS uploader.
7. Connect to Quadravolt Wi-Fi and open the visitor/admin pages.

COMMISSIONING TEST ORDER
1. Upload with servo arms removed and the buzzer disconnected.
2. Confirm all four slots become known and show expected readings.
3. Test each IR sensor and verify Unknown/Occupied/Available API state.
4. Confirm no allocation is allowed while any slot is UNKNOWN.
5. Connect servo supply, common ground, and servo signal leads.
6. Test each servo separately with arms removed; confirm gradual movement and
   correct direction. If direction or travel is wrong, power off and adjust the
   angle constants before attaching barrier arms.
7. Connect buzzer driver only after BC107B pinout and buzzer rating are verified.
8. Test valid QR entry, entry sensor clear/timeout close, and exit sensor flow.
9. Repeat each test several times and record actual results.

LIMITATIONS
- This firmware has not been compiled or physically tested on your particular
  ESP32/model. Compile and test before exhibition use.
- Servo angles and direction may need calibration for the actual barrier geometry.
- Exit gate logic is based on the exit IR sensor; it is not a complete vehicle
  identity/payment validation workflow.
- Billing uses millis() uptime and is interrupted by reboot or power loss.
- Captive portal pop-up behaviour varies by phone OS; manual access is
  http://192.168.4.1/.
- Basic HTTP admin authentication on a local AP is not encrypted production security.
