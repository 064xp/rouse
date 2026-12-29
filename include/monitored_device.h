#pragma once

#include <Arduino.h>
#include <IPAddress.h>
#include <array>

class MonitoredDevice {
  public:
    // Creates a monitored device that pings ip every pingIntervalMs and is
    // considered offline after offlineThresholdMs without a reply.
    // Resolves the device's MAC from ip via ARP during construction.
    MonitoredDevice(
    const IPAddress &ip,
    const String &name,
    unsigned long pingIntervalMs,
    unsigned long offlineThresholdMs
);

    // Called periodically: pings the device and sends a WoL packet if it has
    // been offline longer than offlineThresholdMs.
    void monitor();

    // Returns the device's MAC address (all zeros if ARP resolution failed).
    const std::array<uint8_t, 6> &mac() const { return mac_; }

  private:
    IPAddress ip_;
    std::array<uint8_t, 6> mac_;
    String name_;
    unsigned long pingIntervalMs_;
    unsigned long offlineThresholdMs_;

    // Timers and counters.
    unsigned long lastPingAt_;
    unsigned long pingCount_;
    bool online_;
};
