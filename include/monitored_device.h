#pragma once

#include <Arduino.h>
#include <IPAddress.h>
#include <array>

class MonitoredDevice {
  public:
    // Creates a monitored device that pings ip every pingIntervalMs and is
    // considered offline after offlineThresholdMs without a reply.
    // If a non-zero MAC is provided it is used; otherwise the MAC is resolved
    // from ip via ARP during construction.
    MonitoredDevice(
    const IPAddress &ip,
    const String &name,
    unsigned long pingIntervalMs,
    unsigned long offlineThresholdMs,
    const std::array<uint8_t, 6> &mac = {0, 0, 0, 0, 0, 0}
);

    // Called periodically: pings the device and sends a WoL packet if it has
    // been offline longer than offlineThresholdMs.
    void monitor();

    // Returns the device's MAC address (all zeros if ARP resolution failed).
    const std::array<uint8_t, 6> &mac() const { return mac_; }

  private:
    // Returns true if any byte of the MAC address is non-zero.
    bool isMacSet() const;

    // Attempts ARP resolution if the MAC address is not set yet.
    void resolveMacIfNeeded();

    IPAddress ip_;
    std::array<uint8_t, 6> mac_;
    String name_;
    unsigned long pingIntervalMs_;
    unsigned long offlineThresholdMs_;

    // Timers and counters.
    unsigned long lastPingAt_;
    unsigned long lastSuccessfulPingAt_;
    unsigned long lastWoLPacketAt_;
    bool online_;
};

// Loads persisted device records from NVS and constructs runtime instances
// into out. Returns the number of devices loaded.
size_t load_monitored_devices(MonitoredDevice *out[], size_t max_devices);
