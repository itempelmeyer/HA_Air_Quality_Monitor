#include "web_server.h"
#include "status_json.h"
#include "web_page.h"
#include <WebServer.h>
namespace { WebServer server(80); }
namespace WebServerApp {
void begin() {
    server.on("/", HTTP_GET, [] { server.send_P(200, "text/html", INDEX_HTML); });
    server.on("/api/status", HTTP_GET, [] { server.sendHeader("Cache-Control", "no-store"); server.send(200, "application/json", StatusJson::build()); });
    server.on("/healthz", HTTP_GET, [] { server.send(200, "text/plain", "ok\n"); });
    server.onNotFound([] { server.send(404, "application/json", "{\"error\":\"not_found\"}"); });
    server.begin();
}
void process() { server.handleClient(); }
}

