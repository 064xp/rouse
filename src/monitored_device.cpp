#include "monitored_device.h"

MonitoredDevice::MonitoredDevice(const std::array<uint8_t, 6> &mac,
                                 const String &name,
                                 unsigned long pingIntervalMs,
                                 unsigned long offlineThresholdMs)
    : mac_(mac),
      name_(name),
      pingIntervalMs_(pingIntervalMs),
      offlineThresholdMs_(offlineThresholdMs) {}

void MonitoredDevice::monitor() {}
