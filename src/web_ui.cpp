#include "web_ui.h"

#include <DNSServer.h>
#include <WebServer.h>
#include <WiFi.h>

#include "wifi_helper.h"
#include "wifi_provisioning.h"

static const char *AP_SSID = "Rouse-Setup";
static const char *AP_PASSWORD = "rouse1234";
static const unsigned long CONNECT_TIMEOUT_MS = 15000;

static const char WIFI_HTML[] = R"rawliteral(<!DOCTYPE html>
<html>
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Rouse WiFi Setup</title>
<style>
body { font-family: sans-serif; max-width: 28rem; margin: 2rem auto; padding: 0 1rem; }
label { display: block; margin-top: 1rem; }
input { width: 100%; box-sizing: border-box; padding: .6rem; margin-top: .3rem; }
button { margin-top: 1.5rem; padding: .7rem 1.2rem; width: 100%; }
</style>
</head>
<body>
<h1>WiFi Setup</h1>
<p>Enter the credentials for your local WiFi network.</p>
<form method="POST" action="/save">
<label for="ssid">Network name (SSID)</label>
<input id="ssid" name="ssid" required maxlength="32" autocapitalize="none" autocomplete="off">
<label for="password">Password</label>
<input id="password" name="password" type="password" maxlength="64">
<button type="submit">Connect</button>
</form>
</body>
</html>
)rawliteral";

static const char CONNECTING_HTML[] = R"rawliteral(<!DOCTYPE html>
<html>
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Rouse WiFi Setup</title>
<style>
body { font-family: sans-serif; max-width: 28rem; margin: 2rem auto; padding: 0 1rem; }
</style>
</head>
<body>
<h1>Connecting to WiFi</h1>
<p id="status">Connecting...</p>
<p id="detail"></p>
<p><a href="/">Back to WiFi setup</a></p>
<script>
async function pollStatus() {
  try {
    const response = await fetch('/status');
    const data = await response.json();

    if (data.status === 'connected') {
      document.getElementById('status').textContent =
        'Connected to ' + data.ip;
      window.location = '/';
      return;
    }

    if (data.status === 'failed') {
      document.getElementById('status').textContent =
        'Failed to connect to WiFi';
      document.getElementById('detail').textContent = data.message || '';
      return;
    }

    document.getElementById('status').textContent = 'Connecting...';
  } catch (error) {
    document.getElementById('status').textContent = 'Waiting for device...';
  }

  setTimeout(pollStatus, 1000);
}

pollStatus();
</script>
</body>
</html>
)rawliteral";

static const char INDEX_HTML[] = R"rawliteral(<!DOCTYPE html>
<html>
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Rouse Devices</title>
<style>
body { font-family: sans-serif; max-width: 48rem; margin: 2rem auto; padding: 0 1rem; }
table { width: 100%; border-collapse: collapse; margin-top: 1rem; }
th, td { text-align: left; padding: .5rem; border-bottom: 1px solid #ccc; }
</style>
</head>
<body>
<h1>Rouse Devices</h1>
<p>Device management interface.</p>
<table>
<thead>
<tr><th>Name</th><th>IP</th><th>MAC</th><th>Status</th></tr>
</thead>
<tbody id="devices"></tbody>
</table>
<p id="message">Device list and controls coming soon.</p>
</body>
</html>
)rawliteral";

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
