#include "wifi_helper.h"

#include <WiFi.h>
#include <WiFiUdp.h>
#include <esp_netif.h>
#include <esp_netif_net_stack.h>
#include <lwip/etharp.h>
#include <lwip/tcpip.h>
#include <cstring>

static WiFiUDP udp;

// Prints a WoL magic packet grouped into its 6-byte sync and MAC fields.
static void print_wol_packet(const uint8_t *packet, size_t length) {
    Serial.printf("WoL packet (%u bytes):\n", static_cast<unsigned>(length));
    for (size_t i = 0; i < length; i += 6) {
        Serial.print(i == 0 ? "  sync: " : "  mac:  ");
        for (size_t j = 0; j < 6 && i + j < length; j++) {
            Serial.printf("%02X ", packet[i + j]);
        }
        Serial.println();
    }
}

bool wifi_connect(const char *ssid, const char *password,
                  unsigned long timeout_ms) {
    WiFi.mode(WIFI_STA);
    WiFi.begin(ssid, password);

    const unsigned long start = millis();
    while (WiFi.status() != WL_CONNECTED) {
        if (millis() - start >= timeout_ms) {
            return false;
        }
        delay(250);
    }
    Serial.printf("Connected to %s\n", ssid);
    return true;
}

bool wifi_is_connected() { return WiFi.status() == WL_CONNECTED; }

// Returns the current WiFi subnet's broadcast address, or 0.0.0.0 when not
// connected.
IPAddress wifi_broadcast_ip() {
    if (!wifi_is_connected()) {
        return IPAddress();
    }
    return WiFi.broadcastIP();
}

// Sends an ARP request for ip on the STA interface and polls the ARP table for
// its MAC up to timeout_ms. Returns true and fills mac on success.
bool wifi_resolve_mac(
    const IPAddress &ip,
    std::array<uint8_t, 6> &mac,
    unsigned long timeout_ms
) {
    // Get the ESP's WiFi station interface
    esp_netif_t *esp_netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");

    if (!esp_netif) {
        return false;
    }

    // Get the underlying lwIP network interface
    struct netif *sta = static_cast<struct netif *>(
        esp_netif_get_netif_impl(esp_netif)
    );
    if (!sta) {
        return false;
    }

    // Cast the IP from an Arduino IP to an IP lwIP understands
    ip4_addr_t target;
    ip4_addr_set_u32(&target, static_cast<uint32_t>(ip));

    // Queue an ARP request (q == nullptr sends the request without payload).
    LOCK_TCPIP_CORE();
    etharp_query(sta, &target, nullptr);
    UNLOCK_TCPIP_CORE();

    // Poll the ARP table until we find the MAC for the IP we queried
    const unsigned long start = millis();
    while (millis() - start < timeout_ms) {
        bool resolved = false;

        LOCK_TCPIP_CORE();
        struct eth_addr *eth_ret = nullptr;
        const ip4_addr_t *ip_ret = nullptr;

        if (
            etharp_find_addr(sta, &target, &eth_ret, &ip_ret) >= 0 &&
            eth_ret != nullptr
        ) {
            static const struct eth_addr zero = {{0, 0, 0, 0, 0, 0}};
            if (memcmp(eth_ret->addr, zero.addr, 6) != 0) {
                memcpy(mac.data(), eth_ret->addr, 6);
                resolved = true;
            }
        }
        UNLOCK_TCPIP_CORE();

        if (resolved) {
            return true;
        }
        delay(50);
    }

    return false;
}

bool wifi_send_wol(const std::array<uint8_t, 6> &mac) {
    uint8_t packet[102];
    memset(packet, 0xFF, 6);

    for (int i = 0; i < 16; i++) {
        memcpy(packet + 6 + i * 6, mac.data(), 6);
    }

    print_wol_packet(packet, sizeof(packet));

    IPAddress broadcast = wifi_broadcast_ip();
    if (broadcast == IPAddress()) {
        return false;
    }

    if (!udp.beginPacket(broadcast, 9)) {
        return false;
    }
    if (udp.write(packet, sizeof(packet)) != sizeof(packet)) {
        return false;
    }
    return udp.endPacket() != 0;
}
