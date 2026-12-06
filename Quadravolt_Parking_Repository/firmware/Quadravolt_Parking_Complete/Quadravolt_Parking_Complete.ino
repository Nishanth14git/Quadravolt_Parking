/*
  QUADRAVOLT PARKING - Smart Parking Lot Guide (ESP32-WROOM-32)
  Libraries: ESP32Servo, Adafruit GFX, Adafruit SSD1306.
  Settings are in config.h. All decisions are made on the ESP32.
*/
#include "Quadravolt.h"

void setup() {
  Serial.begin(115200);
  outputsBegin();
  sensorsBegin();
  storageBegin();
  gatesBegin(); 
  webBegin();
  logEvent("BOOT", "System started");
  Serial.println("Open http://192.168.4.1/");
}
 
void loop() {
  webUpdate();
  sensorsUpdate();                 // sensors -> parking events
  if (buttonPressed()) walkIn();   // GPIO4 walk-in button
  parkingUpdate();                 // expiry and timeouts
  gatesUpdate();                   // 5 degree servo steps
  outputsUpdate();                 // LEDs, OLED, buzzer
  storageUpdate();
}
