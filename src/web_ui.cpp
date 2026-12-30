#include "web_ui.h"

#include <DNSServer.h>
#include <WebServer.h>
#include <WiFi.h>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "device_store.h"
#include "monitored_device.h"
#include "web_assets.h"
#include "wifi_helper.h"
#include "wifi_provisioning.h"

static const char *AP_SSID = "Rouse-Setup";
static const char *AP_PASSWORD = "rouse1234";
static const unsigned long CONNECT_TIMEOUT_MS = 15000;

static WebServer server(80);
static DNSServer dns;
static bool dnsStarted = false;
static bool connectAttempted = false;
static unsigned long connectStartedAt = 0;

static bool wifiConnectFailed() {
    if (!connectAttempted) {
        return false;
    }

    const wl_status_t status = WiFi.status();
    if (status == WL_CONNECT_FAILED || status == WL_NO_SSID_AVAIL) {
        return true;
    }

    return millis() - connectStartedAt >= CONNECT_TIMEOUT_MS;
}

static String statusJson() {
    if (wifiIsConnected()) {
        return String("{\"status\":\"connected\",\"ip\":\"") +
               WiFi.localIP().toString() + "\"}";
    }

    if (wifiConnectFailed()) {
        return "{\"status\":\"failed\",\"message\":"
               "\"Could not connect to the WiFi network\"}";
    }

    return "{\"status\":\"connecting\"}";
}

static String jsonEscape(const String &input) {
    String out;
    out.reserve(input.length() + 4);

    for (size_t i = 0; i < input.length(); i++) {
        const char c = input[i];
        switch (c) {
            case '"':
                out += "\\\"";
                break;
            case '\\':
                out += "\\\\";
                break;
            case '\n':
                out += "\\n";
                break;
            case '\r':
                out += "\\r";
                break;
            case '\t':
                out += "\\t";
                break;
            default:
                if (static_cast<unsigned char>(c) < 0x20) {
                    char buffer[7];
                    snprintf(buffer, sizeof(buffer), "\\u%04x",
                             static_cast<unsigned char>(c));
                    out += buffer;
                } else {
                    out += c;
                }
                break;
        }
    }

    return out;
}

static String formatMac(const std::array<uint8_t, 6> &mac) {
    bool allZero = true;
    for (uint8_t byte : mac) {
        if (byte != 0) {
            allZero = false;
            break;
        }
    }
    if (allZero) {
        return "";
    }

    char buffer[18];
    snprintf(buffer, sizeof(buffer), "%02X:%02X:%02X:%02X:%02X:%02X", mac[0],
             mac[1], mac[2], mac[3], mac[4], mac[5]);
    return String(buffer);
}

static bool parseIp(const String &text, uint8_t out[4]) {
    unsigned int a = 0;
    unsigned int b = 0;
    unsigned int c = 0;
    unsigned int d = 0;
    char extra = 0;

    if (sscanf(text.c_str(), "%u.%u.%u.%u%c", &a, &b, &c, &d, &extra) != 4) {
        return false;
    }
    if (a > 255 || b > 255 || c > 255 || d > 255) {
        return false;
    }
    if (a == 0 && b == 0 && c == 0 && d == 0) {
        return false;
    }

    out[0] = static_cast<uint8_t>(a);
    out[1] = static_cast<uint8_t>(b);
    out[2] = static_cast<uint8_t>(c);
    out[3] = static_cast<uint8_t>(d);
    return true;
}

static int hexValue(char c) {
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

static bool parseMac(const String &input, std::array<uint8_t, 6> &out) {
    String text = input;
    text.trim();
    text.replace("-", ":");

    if (text.isEmpty()) {
        out.fill(0);
        return true;
    }

    int tokenStart = 0;
    for (int i = 0; i < 6; i++) {
        int colon = i < 5 ? text.indexOf(':', tokenStart) : -1;
        if (i < 5 && colon < 0) {
            return false;
        }

        String token;
        if (i < 5) {
            token = text.substring(tokenStart, colon);
        } else {
            if (text.indexOf(':', tokenStart) >= 0) {
                return false;
            }
            token = text.substring(tokenStart);
        }
        token.trim();

        if (token.length() < 1 || token.length() > 2) {
            return false;
        }

        int value = 0;
        for (size_t j = 0; j < token.length(); j++) {
            const int digit = hexValue(token[j]);
            if (digit < 0) {
                return false;
            }
            value = (value << 4) | digit;
        }
        out[i] = static_cast<uint8_t>(value);

        if (i < 5) {
            tokenStart = colon + 1;
        }
    }

    return true;
}

static String deviceJson(const MonitoredDevice &device, size_t slot) {
    String json = "{\"slot\":";
    json += static_cast<unsigned long>(slot);
    json += ",\"name\":\"";
    json += jsonEscape(device.name());
    json += "\",\"ip\":\"";
    json += device.ip().toString();
    json += "\",\"mac\":\"";
    json += formatMac(device.mac());
    json += "\",\"online\":";
    json += device.isOnline() ? "true" : "false";
    json += "}";
    return json;
}

static String devicesJson() {
    String json = "[";
    bool first = true;

    for (size_t slot = 0; slot < deviceStore::MAX_DEVICES; slot++) {
        MonitoredDevice *device = monitoredDeviceAt(slot);
        if (device == nullptr) {
            continue;
        }
        if (!first) {
            json += ",";
        }
        json += deviceJson(*device, slot);
        first = false;
    }

    json += "]";
    return json;
}

static void sendJsonError(int code, const char *message) {
    String body = "{\"error\":\"";
    body += jsonEscape(String(message));
    body += "\"}";
    server.send(code, "application/json", body);
}

static void handleDeleteDevice(const String &uri) {
    const String prefix = "/api/devices/";
    if (!uri.startsWith(prefix)) {
        sendJsonError(404, "Not found");
        return;
    }

    const String slotText = uri.substring(prefix.length());
    if (slotText.length() == 0 || slotText.indexOf('/') >= 0) {
        sendJsonError(400, "Invalid device slot");
        return;
    }

    char *end = nullptr;
    const long slot = strtol(slotText.c_str(), &end, 10);
    if (end == slotText.c_str() || *end != '\0' || slot < 0 ||
        slot >= static_cast<long>(deviceStore::MAX_DEVICES)) {
        sendJsonError(400, "Invalid device slot");
        return;
    }

    if (monitoredDeviceAt(static_cast<size_t>(slot)) == nullptr) {
        sendJsonError(404, "Device not found");
        return;
    }

    deviceStore::remove(static_cast<uint8_t>(slot));
    removeMonitoredDevice(static_cast<size_t>(slot));
    server.send(200, "application/json", "{\"removed\":true}");
}

namespace webUi {

void begin() {
    WiFi.mode(WIFI_AP_STA);
    if (WiFi.softAP(AP_SSID, AP_PASSWORD)) {
        const IPAddress apIp = WiFi.softAPIP();
        dns.start(53, "*", apIp);
        dnsStarted = true;
        Serial.printf("Setup AP: %s (password: %s) at http://%s/\n",
                      AP_SSID, AP_PASSWORD, apIp.toString().c_str());
    } else {
        Serial.println("Failed to start setup access point");
    }

    server.on("/hud.css", HTTP_GET, []() {
        server.send(200, "text/css", HUD_CSS);
    });

    server.on("/", HTTP_GET, []() {
        if (wifiIsConnected()) {
            server.send(200, "text/html", INDEX_HTML);
        } else {
            server.send(200, "text/html", WIFI_HTML);
        }
    });

    server.on("/status", HTTP_GET, []() {
        server.send(200, "application/json", statusJson());
    });

    server.on("/save", HTTP_POST, []() {
        String newSsid = server.arg("ssid");
        String newPassword = server.arg("password");
        newSsid.trim();

        if (newSsid.isEmpty()) {
            server.send(400, "text/html",
                        "<html><body><h1>Network name is required</h1>"
                        "<a href=\"/\">Back</a></body></html>");
            return;
        }

        if (!wifiProvisioningSave(newSsid, newPassword)) {
            server.send(500, "text/html",
                        "<html><body><h1>Failed to save credentials</h1>"
                        "<a href=\"/\">Back</a></body></html>");
            return;
        }

        connectAttempted = true;
        connectStartedAt = millis();
        WiFi.mode(WIFI_AP_STA);
        WiFi.begin(newSsid.c_str(), newPassword.c_str());
        server.send(200, "text/html", CONNECTING_HTML);
    });

    server.on("/api/devices", HTTP_GET, []() {
        server.send(200, "application/json", devicesJson());
    });

    server.on("/api/devices", HTTP_POST, []() {
        String name = server.arg("name");
        String ipText = server.arg("ip");
        String macText = server.arg("mac");
        name.trim();
        ipText.trim();
        macText.trim();

        if (name.isEmpty()) {
            sendJsonError(400, "Name is required");
            return;
        }
        if (name.length() >= deviceStore::NAME_LEN) {
            sendJsonError(400, "Name is too long");
            return;
        }

        uint8_t ipBytes[4];
        if (!parseIp(ipText, ipBytes)) {
            sendJsonError(400, "Invalid IP address");
            return;
        }

        std::array<uint8_t, 6> mac{};
        if (!parseMac(macText, mac)) {
            sendJsonError(400, "Invalid MAC address");
            return;
        }

        deviceStore::DeviceRecord rec{};
        std::memcpy(rec.ip, ipBytes, sizeof(rec.ip));
        std::memcpy(rec.mac, mac.data(), mac.size());
        snprintf(rec.name, sizeof(rec.name), "%s", name.c_str());

        const int slot = deviceStore::add(rec);
        if (slot < 0) {
            sendJsonError(507, "Device limit reached");
            return;
        }

        const IPAddress ip(ipBytes[0], ipBytes[1], ipBytes[2], ipBytes[3]);
        if (!addMonitoredDevice(static_cast<uint8_t>(slot), ip, String(rec.name),
                                mac)) {
            deviceStore::remove(static_cast<uint8_t>(slot));
            sendJsonError(500, "Failed to create device");
            return;
        }

        MonitoredDevice *device = monitoredDeviceAt(static_cast<size_t>(slot));
        server.send(201, "application/json", deviceJson(*device, slot));
    });

    server.onNotFound([]() {
        if (server.method() == HTTP_DELETE &&
            server.uri().startsWith("/api/devices/")) {
            handleDeleteDevice(server.uri());
            return;
        }
        if (server.uri().startsWith("/api/")) {
            sendJsonError(404, "Not found");
            return;
        }

        const String location = String("http://") +
                                WiFi.softAPIP().toString() + "/";
        server.sendHeader("Location", location, true);
        server.send(302, "text/plain", "");
    });

    server.begin();
    if (wifiIsConnected()) {
        Serial.printf("Web UI: http://%s/\n",
                      WiFi.localIP().toString().c_str());
    }
}

void handleClient() {
    if (dnsStarted) {
        dns.processNextRequest();
    }
    server.handleClient();
}

}  // namespace webUi
