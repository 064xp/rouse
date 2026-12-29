#include "wifi_helper.h"

#include <WiFi.h>

bool wifi_connect(const char *ssid, const char *password,
                  unsigned long timeout_ms) {
    WiFi.mode(WIFI_STA);
    WiFi.begin(ssid, password);

    const unsigned long start = millis();
    while (WiFi.status() != WL_CONNECTED) {
        if (millis() - start >= timeout_ms) {
            return false;
        }
        delay(250);
    }
    Serial.printf("Connected to %s\n", ssid);
    return true;
}

bool wifi_is_connected() { return WiFi.status() == WL_CONNECTED; }
