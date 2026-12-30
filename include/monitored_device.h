#pragma once

#include <Arduino.h>
#include <IPAddress.h>
#include <array>

class MonitoredDevice {
  public:
    // Creates a monitored device that pings ip every pingIntervalMs and is
    // considered offline after offlineThresholdMs without a reply.
    // If a non-zero MAC is provided it is used; otherwise it is resolved via
    // ARP after the next successful ping.
    // initialPingDelayMs staggers the first ping.
    MonitoredDevice(
    const IPAddress &ip,
    const String &name,
    unsigned long pingIntervalMs,
    unsigned long offlineThresholdMs,
    const std::array<uint8_t, 6> &mac = {0, 0, 0, 0, 0, 0},
    unsigned long initialPingDelayMs = 0
);

    // Returns true when the next ping is due at now.
    bool isPingDue(unsigned long now) const;

    // Performs one ping, updates online state and resolves the MAC if needed.
    // Call only when isPingDue(now) is true; blocks up to the ping timeout.
    void ping();

    // Checks the offline threshold and sends a WoL packet if due.
    // Non-blocking; call every loop iteration.
    void serviceWol(unsigned long now);

    // Returns the device's MAC address (all zeros if ARP resolution failed).
    const std::array<uint8_t, 6> &mac() const { return mac_; }

    const IPAddress &ip() const { return ip_; }
    const String &name() const { return name_; }
    bool isOnline() const { return online_; }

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

    // Timers and state.
    unsigned long nextPingAt_;
    unsigned long lastSuccessfulPingAt_;
    unsigned long lastWoLPacketAt_;
    bool online_;
};

// Loads persisted device records from NVS into runtime slots. Returns the
// number of devices loaded.
size_t loadMonitoredDevices();

// Returns the runtime device in slot, or nullptr if the slot is empty.
MonitoredDevice *monitoredDeviceAt(size_t slot);

// Creates a runtime device in slot. Returns false if the slot is invalid or
// already occupied.
bool addMonitoredDevice(uint8_t slot, const IPAddress &ip, const String &name,
                        const std::array<uint8_t, 6> &mac);

// Destroys the runtime device in slot (does not modify NVS).
void removeMonitoredDevice(size_t slot);
