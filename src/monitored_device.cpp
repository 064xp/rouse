#include "monitored_device.h"

#include <ESP32Ping.h>
#include "wifi_helper.h"

MonitoredDevice::MonitoredDevice(const IPAddress &ip,
                                 const String &name,
                                 unsigned long pingIntervalMs,
                                 unsigned long offlineThresholdMs)
    : ip_(ip),
      mac_({0, 0, 0, 0, 0, 0}),
      name_(name),
      pingIntervalMs_(pingIntervalMs),
      offlineThresholdMs_(offlineThresholdMs),
      lastPingAt_(0),
      pingCount_(0),
      online_(false) {
    if (!wifi_resolve_mac(ip_, mac_)) {
        Serial.printf("Could not resolve MAC for %s\n", ip_.toString().c_str());
    }
}

void MonitoredDevice::monitor() {
    unsigned long now = millis();

    // lastPingAt_ == 0 means no ping has been sent yet.
    // if (lastPingAt_ == 0 or now - lastPingAt_ >= pingIntervalMs_) {
    //     // First ping is due.
    // }

    // ping
}
