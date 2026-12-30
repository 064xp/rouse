#pragma once

#include <Arduino.h>
#include <IPAddress.h>
#include <array>

// Connects to the given access point, blocking until connected or timed out.
// Returns true on success.
bool wifiConnect(const char *ssid, const char *password,
                 unsigned long timeoutMs = 15000);

// Returns true if currently associated with an access point.
bool wifiIsConnected();

// Returns the broadcast address of the current WiFi network, or 0.0.0.0 if
// not connected.
IPAddress wifiBroadcastIp();

// Resolves the MAC address of ip via ARP, blocking up to timeoutMs.
// Stores the result in mac and returns true on success.
bool wifiResolveMac(const IPAddress &ip, std::array<uint8_t, 6> &mac,
                    unsigned long timeoutMs = 3000);

// Sends a Wake-on-LAN magic packet for mac on the local network.
// Returns true if the packet was sent.
bool wifiSendWol(const std::array<uint8_t, 6> &mac);
