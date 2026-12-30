#pragma once

namespace webUi {

// Starts the management web server.
void begin();

// Services incoming HTTP requests. Call once per loop iteration.
void handleClient();

}  // namespace webUi
