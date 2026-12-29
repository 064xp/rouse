#include <Arduino.h>

// Onboard LED on most ESP32-C3 dev boards (e.g. ESP32-C3-DevKitM-1).
// If nothing blinks, try GPIO 2 instead.
#define LED_PIN 8

void setup() {
  pinMode(LED_PIN, OUTPUT);
}

void loop() {
  digitalWrite(LED_PIN, HIGH);
  delay(500);
  digitalWrite(LED_PIN, LOW);
  delay(500);
}
