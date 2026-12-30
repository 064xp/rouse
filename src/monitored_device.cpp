#include "monitored_device.h"

#include <ESP32Ping.h>
#include <cstring>

#include "device_store.h"
#include "wifi_helper.h"

#define WOL_PACKET_FREQ_MS 5000

static constexpr unsigned long DEFAULT_PING_INTERVAL_MS = 5000;
static constexpr unsigned long DEFAULT_OFFLINE_THRESHOLD_MS = 30000;
static constexpr unsigned long MAC_RESOLVE_TIMEOUT_MS = 200;

static MonitoredDevice *devices[deviceStore::MAX_DEVICES] = {nullptr};

MonitoredDevice::MonitoredDevice(const IPAddress &ip,
                                 const String &name,
                                 unsigned long pingIntervalMs,
                                 unsigned long offlineThresholdMs,
                                 const std::array<uint8_t, 6> &mac,
                                 unsigned long initialPingDelayMs)
    : ip_(ip),
      mac_(mac),
      name_(name),
      pingIntervalMs_(pingIntervalMs),
      offlineThresholdMs_(offlineThresholdMs),
      nextPingAt_(millis() + initialPingDelayMs),
      lastSuccessfulPingAt_(millis()),
      lastWoLPacketAt_(0),
      online_(false) {}

bool MonitoredDevice::isMacSet() const {
    for (uint8_t byte : mac_) {
        if (byte != 0) {
            return true;
        }
    }
    return false;
}

void MonitoredDevice::resolveMacIfNeeded() {
    if (isMacSet()) {
        return;
    }

    if (wifiResolveMac(ip_, mac_, MAC_RESOLVE_TIMEOUT_MS)) {
        Serial.printf("Resolved MAC for %s: %02X:%02X:%02X:%02X:%02X:%02X\n",
                      name_.c_str(), mac_[0], mac_[1], mac_[2], mac_[3],
                      mac_[4], mac_[5]);
    } else {
        Serial.printf("Could not resolve MAC for %s\n", name_.c_str());
    }
}

bool MonitoredDevice::isPingDue(unsigned long now) const {
    return static_cast<long>(now - nextPingAt_) >= 0;
}

void MonitoredDevice::ping() {
    unsigned long pingStart = millis();
    bool pingOk = Ping.pingMs(ip_, 1, 100);
    unsigned long pingEnd = millis();

    if (pingOk) {
        Serial.printf(
            "Successfully pinged %s, response after %lu ms\n",
            name_.c_str(),
            pingEnd - pingStart
        );
        lastSuccessfulPingAt_ = pingEnd;
        online_ = true;
        resolveMacIfNeeded();
    } else {
        Serial.printf(
            "Could not ping %s after %lu ms\n",
            name_.c_str(),
            pingEnd - pingStart
        );
        online_ = false;
    }

    nextPingAt_ = pingEnd + pingIntervalMs_;
}

void MonitoredDevice::serviceWol(unsigned long now) {
    if (now - lastSuccessfulPingAt_ < offlineThresholdMs_) {
        return;
    }
    if (lastWoLPacketAt_ != 0 &&
        now - lastWoLPacketAt_ < WOL_PACKET_FREQ_MS) {
        return;
    }

    Serial.printf(
        "%s has been offline for more than %lu ms\n",
        name_.c_str(), offlineThresholdMs_
    );

    if (!isMacSet()) {
        Serial.printf(
            "Cannot send WoL to %s: MAC not resolved\n",
            name_.c_str()
        );
    } else {
        bool wolSent = wifiSendWol(mac_);

        if (!wolSent) {
            Serial.printf(
                "Failed to send WoL packet to %s\n",
                name_.c_str()
            );
        } else {
            Serial.printf(
                "Sent WoL packet successfully to %s\n",
                name_.c_str()
            );
        }
    }

    lastWoLPacketAt_ = now;
}

size_t loadMonitoredDevices() {
    for (size_t slot = 0; slot < deviceStore::MAX_DEVICES; slot++) {
        delete devices[slot];
        devices[slot] = nullptr;
    }

    // Count valid records first so initial pings can be staggered evenly.
    size_t validCount = 0;
    for (size_t slot = 0; slot < deviceStore::MAX_DEVICES; slot++) {
        deviceStore::DeviceRecord rec;
        if (deviceStore::load(static_cast<uint8_t>(slot), rec)) {
            validCount++;
        }
    }

    size_t loaded = 0;
    for (size_t slot = 0; slot < deviceStore::MAX_DEVICES; slot++) {
        deviceStore::DeviceRecord rec;
        if (!deviceStore::load(static_cast<uint8_t>(slot), rec)) {
            continue;
        }

        IPAddress ip(rec.ip[0], rec.ip[1], rec.ip[2], rec.ip[3]);
        std::array<uint8_t, 6> mac;
        std::memcpy(mac.data(), rec.mac, mac.size());

        // Spread the initial pings evenly across one ping interval.
        const unsigned long initialPingDelayMs =
            (static_cast<unsigned long>(loaded) * DEFAULT_PING_INTERVAL_MS) /
            static_cast<unsigned long>(validCount);

        devices[slot] = new MonitoredDevice(
            ip, String(rec.name), DEFAULT_PING_INTERVAL_MS,
            DEFAULT_OFFLINE_THRESHOLD_MS, mac, initialPingDelayMs);
        loaded++;
    }

    Serial.printf("Loaded %u device(s) from NVS\n",
                  static_cast<unsigned>(loaded));
    return loaded;
}

MonitoredDevice *monitoredDeviceAt(size_t slot) {
    if (slot >= deviceStore::MAX_DEVICES) {
        return nullptr;
    }
    return devices[slot];
}

bool addMonitoredDevice(uint8_t slot, const IPAddress &ip, const String &name,
                        const std::array<uint8_t, 6> &mac) {
    if (slot >= deviceStore::MAX_DEVICES || devices[slot] != nullptr) {
        return false;
    }
    devices[slot] = new MonitoredDevice(
        ip, name, DEFAULT_PING_INTERVAL_MS, DEFAULT_OFFLINE_THRESHOLD_MS, mac);
    return devices[slot] != nullptr;
}

void removeMonitoredDevice(size_t slot) {
    if (slot >= deviceStore::MAX_DEVICES) {
        return;
    }
    delete devices[slot];
    devices[slot] = nullptr;
}
