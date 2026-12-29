#pragma once

#include <Arduino.h>
#include <array>

class MonitoredDevice {
  public:
    MonitoredDevice(
    const std::array<uint8_t, 6> &mac,
    const String &name,
    unsigned long pingIntervalMs,
    unsigned long offlineThresholdMs
);

    // Called periodically: pings the device and sends a WoL packet if it has
    // been offline longer than offlineThresholdMs.
    void monitor();

  private:
    std::array<uint8_t, 6> mac_;
    String name_;
    unsigned long pingIntervalMs_;
    unsigned long offlineThresholdMs_;

    // Timers and counters.
    unsigned long lastPingAt_ = 0;
    unsigned long pingCount_ = 0;
    bool online_ = false;
};
