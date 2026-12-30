#include <Arduino.h>

#include "device_store.h"
#include "monitored_device.h"
#include "wifi_helper.h"
#include "wifi_provisioning.h"

static MonitoredDevice *devices[device_store::MAX_DEVICES] = {nullptr};
static size_t deviceCount = 0;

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

    deviceCount = load_monitored_devices(devices, device_store::MAX_DEVICES);
}

void loop() {
    for (size_t i = 0; i < deviceCount; i++) {
        devices[i]->monitor();
    }
    delay(500);
}
