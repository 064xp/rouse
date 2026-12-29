#pragma once

#include <Arduino.h>
#include <IPAddress.h>
#include <array>

// Connects to the given access point, blocking until connected or timed out.
// Returns true on success.
bool wifi_connect(const char *ssid, const char *password,
                  unsigned long timeout_ms = 15000);

// Returns true if currently associated with an access point.
bool wifi_is_connected();

// Resolves the MAC address of ip via ARP, blocking up to timeout_ms.
// Stores the result in mac and returns true on success.
bool wifi_resolve_mac(const IPAddress &ip, std::array<uint8_t, 6> &mac,
                      unsigned long timeout_ms = 3000);
