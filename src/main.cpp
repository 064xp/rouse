#include <Arduino.h>
#include "monitored_device.h"
#include "wifi_helper.h"

// WIFI_SSID and WIFI_PASSWORD are injected via build_flags from the environment.
#ifndef WIFI_SSID
#error "WIFI_SSID is not set; export WIFI_SSID before building"
#endif
#ifndef WIFI_PASSWORD
#error "WIFI_PASSWORD is not set; export WIFI_PASSWORD before building"
#endif

// Onboard LED on most ESP32-C3 dev boards (e.g. ESP32-C3-DevKitM-1).
// If nothing blinks, try GPIO 2 instead.
#define LED_PIN 8

void setup() {
    Serial.begin(115200);
    pinMode(LED_PIN, OUTPUT);

    if (String(WIFI_SSID).isEmpty() || String(WIFI_PASSWORD).isEmpty()) {
        Serial.println("WiFi credentials not set at build time");
    } else if (!wifi_connect(WIFI_SSID, WIFI_PASSWORD)) {
        Serial.println("WiFi connect failed");
    }

    // Test: create a monitored device, resolve its MAC via ARP and print it.
    MonitoredDevice device(IPAddress(192, 168, 1, 82), "yam", 5000, 30000);
    const auto &mac = device.mac();
    Serial.printf("MAC: %02X:%02X:%02X:%02X:%02X:%02X\n", mac[0], mac[1],
                  mac[2], mac[3], mac[4], mac[5]);
}

void loop() {
    digitalWrite(LED_PIN, HIGH);
    delay(500);
    digitalWrite(LED_PIN, LOW);
    delay(500);
}
