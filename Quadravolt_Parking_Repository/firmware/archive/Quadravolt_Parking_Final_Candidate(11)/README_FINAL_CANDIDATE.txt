QUADRAVOLT PARKING - REVISED CANDIDATE PACKAGE

IMPORTANT: This package is NOT claimed as hardware-verified. The firmware source and web files were statically inspected and patched, but no ESP32 board, servo, sensors, or Arduino toolchain was available for physical/compile validation.

Changes included:
- Walk-in assignments are no longer counted as QR reservations.
- Pending walk-in slots remain protected from re-allocation and display as Assigned to walk-in / WALK.
- Occupied slot red LEDs blink; reserved slots remain yellow; free slots green; unknown slots all off.
- Scanner retains manual token entry if camera scanning is unsupported.
- QR generation is NOT included in this candidate; visitor page displays the opaque token for manual scanner entry. A local QR encoder still needs to be integrated before claiming QR generation is complete.
- Admin page has explicit sign-in and CSV download controls.
- CSV includes visitor identity/vehicle/type/slot/status and fee data with quoted fields.
- Status API reports servo attachment and commanded gate angles for diagnostics.
- LittleFS no longer auto-formats on mount failure.

AP: SSID Quadravolt Wi-Fi | Password CHANGE_ME_WIFI_PASSWORD | URL http://192.168.4.1/
Visitor: / | Admin: /admin | Scanner: /scan
Admin credentials: admin / CHANGE_ME_ADMIN_PASSWORD (change before public demonstration).

Libraries expected: ESP32 Arduino core, ArduinoJson 7.x, ESP32Servo, Adafruit GFX, Adafruit SSD1306.
Upload the data/ folder to ESP32 LittleFS using the LittleFS data upload tool. The sketch folder name must match Quadravolt_Parking_Complete.ino.

Servo diagnostic: firmware only reports whether Servo.attach succeeded and the commanded angle. A servo that still does not move may have a power, ground, signal, mechanical-load, or damaged-servo problem. Use a regulated separate 5V supply with common ground; do not power SG90 from ESP32 3V3. Keep hands clear of the moving barrier during tests.

Exit gate logic remains intentionally interlocked: it opens only when a parked visitor exists and all four slot sensors are known. Entry gate also requires all four slot sensors known. If any sensor remains Unknown, gate remains closed by design.


QR RESERVATION ADD-ON: data/qrcode.min.js is now included. After /api/reserve returns a token, index.html renders an offline QR from that token and offers SVG download. Upload the entire data folder to LittleFS, not just the HTML files. See README_QR_RESERVATION.txt.
