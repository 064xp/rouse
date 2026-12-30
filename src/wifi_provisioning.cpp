#include "wifi_provisioning.h"

#include <DNSServer.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>

static const char *PREF_NAMESPACE = "wifi";
static const char *PREF_SSID = "ssid";
static const char *PREF_PASSWORD = "password";
static const char *AP_SSID = "Rouse-Setup";

static const char PORTAL_HTML[] = R"rawliteral(<!DOCTYPE html>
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

static const char SAVED_HTML[] = R"rawliteral(<!DOCTYPE html>
<html>
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Rouse WiFi Setup</title>
</head>
<body>
<h1>Credentials saved</h1>
<p>The device is now connecting to your WiFi network.</p>
</body>
</html>
)rawliteral";

bool wifi_provisioning_load(String &ssid, String &password) {
    Preferences prefs;
    if (!prefs.begin(PREF_NAMESPACE, true)) {
        return false;
    }
    ssid = prefs.getString(PREF_SSID, "");
    password = prefs.getString(PREF_PASSWORD, "");
    prefs.end();
    return !ssid.isEmpty();
}

bool wifi_provisioning_run_portal(String &ssid, String &password) {
    WiFi.mode(WIFI_AP);
    if (!WiFi.softAP(AP_SSID)) {
        Serial.println("Failed to start configuration access point");
        return false;
    }

    const IPAddress apIp = WiFi.softAPIP();
    Serial.printf("Configuration portal started: connect to \"%s\" and "
                  "open http://%s/\n",
                  AP_SSID, apIp.toString().c_str());

    DNSServer dns;
    dns.start(53, "*", apIp);

    WebServer server(80);
    bool submitted = false;
    bool saved = false;

    server.on("/", HTTP_GET, [&server]() {
        server.send(200, "text/html", PORTAL_HTML);
    });

    server.on("/save", HTTP_POST, [&server, &submitted, &saved, &ssid,
                                   &password]() {
        String newSsid = server.arg("ssid");
        String newPassword = server.arg("password");
        newSsid.trim();

        if (newSsid.isEmpty()) {
            server.send(400, "text/html",
                        "<html><body><h1>Network name is required</h1>"
                        "<a href=\"/\">Back</a></body></html>");
            return;
        }

        Preferences prefs;
        if (!prefs.begin(PREF_NAMESPACE, false)) {
            server.send(500, "text/html",
                        "<html><body><h1>Failed to save credentials</h1>"
                        "<a href=\"/\">Back</a></body></html>");
            return;
        }
        const bool ok =
            prefs.putString(PREF_SSID, newSsid) == newSsid.length() &&
            prefs.putString(PREF_PASSWORD, newPassword) == newPassword.length();
        prefs.end();

        if (!ok) {
            server.send(500, "text/html",
                        "<html><body><h1>Failed to save credentials</h1>"
                        "<a href=\"/\">Back</a></body></html>");
            return;
        }

        ssid = newSsid;
        password = newPassword;
        saved = true;
        submitted = true;
        server.send(200, "text/html", SAVED_HTML);
    });

    server.onNotFound([&server, &apIp]() {
        server.sendHeader("Location",
                          String("http://") + apIp.toString() + "/", true);
        server.send(302, "text/plain", "");
    });

    server.begin();

    while (!submitted) {
        dns.processNextRequest();
        server.handleClient();
        delay(10);
    }

    // Give the client a moment to receive the confirmation page before the
    // access point is torn down.
    delay(500);
    server.stop();
    dns.stop();
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_OFF);

    return saved;
}
