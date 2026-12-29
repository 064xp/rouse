#pragma once

#include <Arduino.h>

// Connects to the given access point, blocking until connected or timed out.
// Returns true on success.
bool wifi_connect(const char *ssid, const char *password,
                  unsigned long timeout_ms = 15000);

// Returns true if currently associated with an access point.
bool wifi_is_connected();
