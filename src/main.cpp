#include <Arduino.h>

#include "device_store.h"
#include "monitored_device.h"
#include "web_ui.h"
#include "wifi_helper.h"
#include "wifi_provisioning.h"

static MonitoredDevice *devices[deviceStore::MAX_DEVICES] = {nullptr};

void setup() {
    Serial.begin(115200);

    String ssid;
    String password;
    bool connected = false;

    if (wifiProvisioningLoad(ssid, password)) {
        Serial.printf("Connecting to WiFi network %s\n", ssid.c_str());
        connected = wifiConnect(ssid.c_str(), password.c_str());
        if (!connected) {
            Serial.println("WiFi connect failed");
        }
    } else {
        Serial.println("No WiFi credentials stored");
    }

    while (!connected) {
        if (!wifiProvisioningRunPortal(ssid, password)) {
            Serial.println("WiFi provisioning failed; retrying");
            delay(1000);
            continue;
        }
        Serial.printf("Connecting to WiFi network %s\n", ssid.c_str());
        connected = wifiConnect(ssid.c_str(), password.c_str());
        if (!connected) {
            Serial.println("WiFi connect failed; restarting portal");
        }
    }

    loadMonitoredDevices(devices, deviceStore::MAX_DEVICES);

    webUi::begin();
}

void loop() {
    webUi::handleClient();

    const unsigned long pingNow = millis();

    // Ping at most one device per loop iteration.
    for (size_t slot = 0; slot < deviceStore::MAX_DEVICES; slot++) {
        MonitoredDevice *device = devices[slot];
        if (device != nullptr && device->isPingDue(pingNow)) {
            device->ping();
            break;
        }
    }

    // Refresh time after a potentially blocking ping so the WoL check does
    // not compare against a stale timestamp.
    const unsigned long wolNow = millis();

    // WoL checks are non-blocking.
    for (size_t slot = 0; slot < deviceStore::MAX_DEVICES; slot++) {
        MonitoredDevice *device = devices[slot];
        if (device != nullptr) {
            device->serviceWol(wolNow);
        }
    }

    delay(1);
}
