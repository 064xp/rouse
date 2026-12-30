#include <Arduino.h>
#include "monitored_device.h"
#include "wifi_helper.h"
#include "wifi_provisioning.h"

#include "wifi_provisioning.h"
MonitoredDevice *device1 = nullptr;
void setup() {
    Serial.begin(115200);

    String ssid;
    String password;
    bool connected = false;

    if (wifi_provisioning_load(ssid, password)) {
        Serial.printf("Connecting to WiFi network %s\n", ssid.c_str());
        connected = wifi_connect(ssid.c_str(), password.c_str());
        if (!connected) {
            Serial.println("WiFi connect failed");
        }
    } else {
        Serial.println("No WiFi credentials stored");
    }

    while (!connected) {
        if (!wifi_provisioning_run_portal(ssid, password)) {
            Serial.println("WiFi provisioning failed; retrying");
            delay(1000);
            continue;
        }
        Serial.printf("Connecting to WiFi network %s\n", ssid.c_str());
        connected = wifi_connect(ssid.c_str(), password.c_str());
        if (!connected) {
            Serial.println("WiFi connect failed; restarting portal");
        }
    }

    // Test: create a monitored device, resolve its MAC via ARP and print it.
    device1 =
        new MonitoredDevice(IPAddress(192, 168, 1, 82), "yam", 5000, 30000);
    const auto &mac = device1->mac();
    Serial.printf("MAC: %02X:%02X:%02X:%02X:%02X:%02X\n", mac[0], mac[1],
                  mac[2], mac[3], mac[4], mac[5]);
}

void loop() {
    if (device1 != nullptr) {
        device1->monitor();
    }
    delay(500);
}
