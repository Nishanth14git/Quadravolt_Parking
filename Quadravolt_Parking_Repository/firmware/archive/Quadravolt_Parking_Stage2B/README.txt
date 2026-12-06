QUADRAVOLT PARKING - STAGE 2B UPDATE

Adds common captive-portal detection routes and updates the visitor map to match the submitted physical layout:
Entry upper-left; P1 upper-right; P2 middle-left; P3 middle-right; P4 lower-left; Exit lower-right; central driving aisle.
The allocated slot is highlighted blue; other bays show live occupied/reserved/available colors.

The Stage 2A firmware already included wildcard DNS redirection and a few captive-portal routes. This update adds common OS probe routes.
Wi-Fi: Quadravolt Wi-Fi / CHANGE_ME_WIFI_PASSWORD
Visitor: http://192.168.4.1/
Admin: http://192.168.4.1/admin
Scanner: http://192.168.4.1/scan

INSTALL:
1. Back up the current Stage2A folder.
2. Open the folder Quadravolt_Parking_Stage2B and use Quadravolt_Parking_Stage2B.ino.
3. Replace data/index.html with the supplied revised file. Keep admin.html and scanner.html.
4. Upload firmware first.
5. Upload the complete data folder to LittleFS.
6. Test using a phone connected to the ESP32 AP.

IMPORTANT LIMITATIONS:
- Captive portal pop-up behaviour varies by phone/OS. HTTPS cannot be transparently redirected.
- No servo gate actuation added.
- Scanner page still accepts token manually; camera scanning is not implemented.
- QR image generation still requires qrcode.min.js in LittleFS; it is not bundled.
- Admin page is basic status only and has no authentication.
- Reservation expiry/persistence and allocation limitations remain unchanged.
- This package has not been compiled or hardware-tested by the assistant. Test incrementally.
