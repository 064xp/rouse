#include "monitored_device.h"

#include <ESP32Ping.h>
#include <cstring>

#include "device_store.h"
#include "wifi_helper.h"

#define WOL_PACKET_FREQ_MS 5000

static constexpr unsigned long DEFAULT_PING_INTERVAL_MS = 5000;
static constexpr unsigned long DEFAULT_OFFLINE_THRESHOLD_MS = 30000;

MonitoredDevice::MonitoredDevice(const IPAddress &ip,
                                 const String &name,
                                 unsigned long pingIntervalMs,
                                 unsigned long offlineThresholdMs,
                                 const std::array<uint8_t, 6> &mac)
    : ip_(ip),
      mac_(mac),
      name_(name),
      pingIntervalMs_(pingIntervalMs),
      offlineThresholdMs_(offlineThresholdMs),
      lastPingAt_(0),
      lastSuccessfulPingAt_(millis()),
      lastWoLPacketAt_(0),
      online_(false) {
    resolveMacIfNeeded();
}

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

    if (wifi_resolve_mac(ip_, mac_)) {
        Serial.printf("Resolved MAC for %s: %02X:%02X:%02X:%02X:%02X:%02X\n",
                      name_.c_str(), mac_[0], mac_[1], mac_[2], mac_[3],
                      mac_[4], mac_[5]);
    } else {
        Serial.printf("Could not resolve MAC for %s\n", name_.c_str());
    }
}

void MonitoredDevice::monitor() {
    unsigned long pingStart = millis();

    // If a ping is due
    if (lastPingAt_ == 0 or pingStart - lastPingAt_ >= pingIntervalMs_) {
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
        lastPingAt_ = millis();
    }

    // If last successful ping is older than threshold, time to do something about it
    unsigned long now = millis();
    if (
        now - lastSuccessfulPingAt_ >= offlineThresholdMs_ and
        (
            lastWoLPacketAt_ == 0 or
            now - lastWoLPacketAt_ >= WOL_PACKET_FREQ_MS
        )
    ) {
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
            bool wolSent = wifi_send_wol(mac_);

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

        lastWoLPacketAt_ = millis();
    }
}

size_t load_monitored_devices(MonitoredDevice *out[], size_t max_devices) {
    if (out == nullptr || max_devices == 0) {
        return 0;
    }

    device_store::DeviceRecord records[device_store::MAX_DEVICES];
    const size_t count =
        device_store::load_all(records, device_store::MAX_DEVICES);

    size_t loaded = 0;
    for (size_t i = 0; i < count && loaded < max_devices; i++) {
        const device_store::DeviceRecord &rec = records[i];

        IPAddress ip(rec.ip[0], rec.ip[1], rec.ip[2], rec.ip[3]);
        std::array<uint8_t, 6> mac;
        std::memcpy(mac.data(), rec.mac, mac.size());

        out[loaded++] = new MonitoredDevice(
            ip, String(rec.name), DEFAULT_PING_INTERVAL_MS,
            DEFAULT_OFFLINE_THRESHOLD_MS, mac);
    }

    Serial.printf("Loaded %u device(s) from NVS\n",
                  static_cast<unsigned>(loaded));
    return loaded;
}
