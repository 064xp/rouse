#pragma once

#include <Arduino.h>

// Loads WiFi credentials from non-volatile storage.
// Returns true if a non-empty SSID is stored (empty password is allowed).
bool wifiProvisioningLoad(String &ssid, String &password);

// Starts an open configuration access point with a captive web portal and
// blocks until the user submits credentials. The submitted credentials are
// saved to non-volatile storage and returned via ssid/password.
// Returns true when credentials were saved.
bool wifiProvisioningRunPortal(String &ssid, String &password);
