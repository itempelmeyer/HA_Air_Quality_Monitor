#include <Arduino.h>
#include "app_state.h"
#include "config.h"
#include "firmware_info.h"
#include "mqtt_manager.h"
#include "network_manager.h"
#include "sensor_manager.h"
#include "web_server.h"
namespace {
uint64_t busyUs = 0;
uint32_t loadWindowMs = 0;
void configureAntenna() {
#if defined(CONFIG_IDF_TARGET_ESP32C6)
    pinMode(Config::ANTENNA_SWITCH_ENABLE_PIN, OUTPUT);
    pinMode(Config::ANTENNA_SELECT_PIN, OUTPUT);
    digitalWrite(Config::ANTENNA_SWITCH_ENABLE_PIN, LOW);
    digitalWrite(Config::ANTENNA_SELECT_PIN, Config::USE_EXTERNAL_ANTENNA ? HIGH : LOW);
    Serial.printf("Wi-Fi antenna: %s\n", Config::USE_EXTERNAL_ANTENNA ? "external U.FL" : "on-board ceramic");
#else
    Serial.println("Wi-Fi antenna: external module connector");
#endif
}
}
void setup() {
    Serial.begin(115200); delay(300); Serial.println("\nAir Quality Monitor starting");
    Serial.printf("Firmware version: %s\n", FirmwareInfo::current().version);
    FirmwareInfo::beginTrial();
    configureAntenna(); SensorManager::begin(); Connectivity::begin(); MqttManager::begin(); WebServerApp::begin(); loadWindowMs = millis();
}
void loop() {
    uint64_t startedUs = micros();
    Connectivity::process(); SensorManager::process(); MqttManager::process(); WebServerApp::process();
    FirmwareInfo::checkTrial();
    busyUs += static_cast<uint32_t>(micros() - startedUs);
    uint32_t elapsedMs = millis() - loadWindowMs;
    if (elapsedMs >= 5000) { AppState::setLoopLoadPct(min(100.0f, busyUs / (elapsedMs * 10.0f))); busyUs = 0; loadWindowMs = millis(); }
    delay(1);
}

