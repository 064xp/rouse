#pragma once

#include <Arduino.h>

// Loads WiFi credentials from non-volatile storage.
// Returns true if a non-empty SSID is stored (empty password is allowed).
bool wifiProvisioningLoad(String &ssid, String &password);

// Saves WiFi credentials to non-volatile storage.
// Returns true on success.
bool wifiProvisioningSave(const String &ssid, const String &password);
