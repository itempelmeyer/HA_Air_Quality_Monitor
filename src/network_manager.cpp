#include "network_manager.h"
#include "config.h"
#include "secrets.h"
#include <ESPmDNS.h>
#include <WiFi.h>
namespace {
uint32_t lastAttemptMs = 0;
bool mdnsStarted = false;
void connect() {
    lastAttemptMs = millis();
    WiFi.mode(WIFI_STA);
    WiFi.setHostname(Config::HOSTNAME);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    Serial.printf("Connecting to Wi-Fi '%s'...\n", WIFI_SSID);
}
void startMdns() {
    if (mdnsStarted || WiFi.status() != WL_CONNECTED) return;
    mdnsStarted = MDNS.begin(Config::HOSTNAME);
    if (mdnsStarted) {
        MDNS.addService("http", "tcp", 80);
        Serial.printf("Web UI: http://%s.local\n", Config::HOSTNAME);
    } else Serial.println("Fault: mDNS failed to start");
}
}
namespace Connectivity {
void begin() { connect(); }
void process() {
    if (WiFi.status() == WL_CONNECTED) { startMdns(); return; }
    mdnsStarted = false;
    if (millis() - lastAttemptMs >= Config::WIFI_RETRY_INTERVAL_MS) connect();
}
bool connected() { return WiFi.status() == WL_CONNECTED; }
}

