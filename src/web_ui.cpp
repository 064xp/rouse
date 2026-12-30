#include "web_ui.h"

#include <WebServer.h>
#include <WiFi.h>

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

namespace webUi {

void begin() {
    server.on("/", HTTP_GET, []() {
        server.send(200, "text/html", INDEX_HTML);
    });
    server.onNotFound([]() {
        server.send(404, "text/plain", "Not found");
    });
    server.begin();
    Serial.printf("Web UI started at http://%s/\n",
                  WiFi.localIP().toString().c_str());
}

void handleClient() { server.handleClient(); }

}  // namespace webUi
