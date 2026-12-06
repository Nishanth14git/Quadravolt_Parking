QUADRAVOLT OFFLINE RESERVATION QR ADD-ON

This package adds data/qrcode.min.js and updates data/index.html. The QR is generated locally in the visitor browser from the 32-character reservation token returned by /api/reserve. No internet/CDN is needed. The entrance scanner reads that token and posts it to /api/verify-qr; the ESP32 remains the authority and validates expiry, reservation type, reuse and assigned slot.

UPLOAD BOTH PARTS:
1) Upload the .ino using Arduino IDE. Keep QuadravoltTypes.h beside the .ino.
2) Keep the complete data folder (index.html, admin.html, scanner.html, qrcode.min.js) beside the .ino.
3) Upload the data folder to ESP32 LittleFS using the ESP32 LittleFS uploader.

After booking, the visitor page should show a QR and a Download QR image button. The QR encodes the token only (not personal details). At the entrance open /scan, scan the QR or paste the token, and verify. A successful response must say ENTRY AUTHORISED.

LIMITATIONS / VALIDATION:
- This is a source/package update, not a claim of ESP32 hardware testing. Compile and test on the target board.
- Camera scanning still depends on browser BarcodeDetector and camera permission. Manual token entry remains available.
- The QR library is bundled locally and must be uploaded to LittleFS. If /qrcode.min.js returns 404, the LittleFS upload did not include it.
