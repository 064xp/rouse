#include "web_ui.h"

#include <DNSServer.h>
#include <WebServer.h>
#include <WiFi.h>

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

    server.onNotFound([]() {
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
