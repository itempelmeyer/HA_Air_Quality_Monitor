#include "status_json.h"
#include "app_state.h"
#include "config.h"
#include "firmware_info.h"
#include <ESP.h>
#include <WiFi.h>
#include <esp_system.h>
namespace {
void addFloat(String &json, float value, uint8_t decimals) { if (isnan(value)) json += "null"; else json += String(value, static_cast<unsigned int>(decimals)); }
void addEscaped(String &json, const String &value) {
    json += '"';
    for (const char c : value) { if (c == '"' || c == '\\') json += '\\'; if (c >= 0x20) json += c; }
    json += '"';
}
}
namespace StatusJson {
String build() {
    SensorReadings s = AppState::sensor();
    String json; json.reserve(1400);
    json += "{\"device\":{\"name\":\"" + String(Config::DEVICE_NAME) + "\",\"hostname\":\"" + Config::HOSTNAME + "\",\"firmware_version\":";
    addEscaped(json, FirmwareInfo::current().version);
    json += ",\"firmware_product\":"; addEscaped(json, FirmwareInfo::current().product);
    json += ",\"firmware_trial\":" + String(FirmwareInfo::trialPending() ? "true" : "false") + "},";
    json += "\"sensor\":{\"connected\":" + String(s.connected ? "true" : "false") + ",\"valid\":" + String(s.dataValid ? "true" : "false");
    json += ",\"temperature_c\":"; addFloat(json, s.temperatureC, 2);
    json += ",\"humidity_pct\":"; addFloat(json, s.humidityPct, 2);
    json += ",\"pressure_hpa\":"; addFloat(json, s.pressureHpa, 2);
    json += ",\"gas_resistance_kohm\":"; addFloat(json, s.gasResistanceKohm, 2);
    json += ",\"iaq\":"; addFloat(json, s.dataValid ? s.iaq : NAN, 1);
    json += ",\"eco2_ppm\":"; addFloat(json, s.dataValid ? s.eco2Ppm : NAN, 0);
    json += ",\"iaq_accuracy\":";
    json += s.dataValid && s.iaqAccuracy >= 0 ? String(s.iaqAccuracy) : String("null");
    json += ",\"supply_voltage_v\":"; addFloat(json, s.supplyVoltage, 3);
    json += ",\"sample_count\":" + String(s.sampleCount) + ",\"sample_age_ms\":";
    json += s.sampleCount ? String(millis() - s.lastSampleMs) : String("null");
#if defined(ENABLE_BSEC3) || defined(ENABLE_BSEC2)
    json += s.bsecReady ? ",\"bsec_status\":\"ready\"" : ",\"bsec_status\":\"initialization_failed\"";
#else
    json += ",\"bsec_status\":\"disabled\"";
#endif
    json += ",\"last_error\":";
    addEscaped(json, s.lastError); json += "},";
    json += "\"wifi\":{\"connected\":" + String(WiFi.isConnected() ? "true" : "false") + ",\"ssid\":"; addEscaped(json, WiFi.SSID());
    json += ",\"ip\":\"" + WiFi.localIP().toString() + "\",\"channel\":" + String(WiFi.channel()) + ",\"rssi_dbm\":" + String(WiFi.RSSI()) + "},";
    json += "\"system\":{\"uptime_s\":" + String(millis() / 1000ULL) + ",\"free_heap_bytes\":" + String(ESP.getFreeHeap());
    json += ",\"min_free_heap_bytes\":" + String(ESP.getMinFreeHeap()) + ",\"heap_size_bytes\":" + String(ESP.getHeapSize());
    json += ",\"cpu_mhz\":" + String(ESP.getCpuFreqMHz()) + ",\"loop_load_pct\":" + String(AppState::loopLoadPct(), 1);
    json += ",\"internal_temperature_c\":"; addFloat(json, temperatureRead(), 1);
    json += ",\"reset_reason\":" + String(static_cast<int>(esp_reset_reason())) + "},\"faults\":[";
    bool comma = false;
    auto fault = [&](const char *text) { if (comma) json += ','; addEscaped(json, text); comma = true; };
    if (!WiFi.isConnected()) fault("wifi_disconnected");
    if (!s.connected) fault("bme688_not_found"); else if (!s.dataValid) fault("bme688_data_invalid");
    if (ESP.getFreeHeap() < 30000) fault("low_heap");
    json += "]}";
    return json;
}
}

