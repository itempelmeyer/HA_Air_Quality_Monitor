#include "mqtt_manager.h"
#include "config.h"
#include "firmware_info.h"
#include "network_manager.h"
#include "secrets.h"
#include "status_json.h"
#include <PubSubClient.h>
#include <WiFi.h>
namespace {
WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);
uint32_t lastConnectMs = 0, lastPublishMs = 0;
String topic(const char *suffix) { return String(Config::MQTT_BASE_TOPIC) + "/" + suffix; }
void discovery(const char *object, const char *name, const char *valueTemplate, const char *unit,
               const char *deviceClass = nullptr, const char *stateClass = "measurement") {
    String payload = "{\"name\":\"" + String(name) + "\",\"uniq_id\":\"air_quality_monitor_" + object + "\",";
    payload += "\"stat_t\":\"" + topic("state") + "\",\"val_tpl\":\"" + valueTemplate + "\",";
    if (unit && *unit) payload += "\"unit_of_meas\":\"" + String(unit) + "\",";
    if (deviceClass) payload += "\"dev_cla\":\"" + String(deviceClass) + "\",";
    if (stateClass) payload += "\"stat_cla\":\"" + String(stateClass) + "\",";
    payload += "\"avty_t\":\"" + topic("availability") + "\",\"dev\":{\"ids\":[\"air_quality_monitor\"],\"name\":\"" + Config::DEVICE_NAME + "\",\"mdl\":\"ESP32 + ENV Pro\",\"mf\":\"DIY\",\"sw_version\":\"" + FirmwareInfo::current().version + "\"}}";
    mqtt.publish((String("homeassistant/sensor/air_quality_monitor/") + object + "/config").c_str(), payload.c_str(), true);
}
void publishDiscovery() {
    discovery("temperature", "Temperature", "{{ value_json.sensor.temperature_c }}", "°C", "temperature");
    discovery("humidity", "Humidity", "{{ value_json.sensor.humidity_pct }}", "%", "humidity");
    discovery("pressure", "Pressure", "{{ value_json.sensor.pressure_hpa }}", "hPa", "atmospheric_pressure");
    discovery("gas_resistance", "Gas resistance", "{{ value_json.sensor.gas_resistance_kohm }}", "kΩ");
    discovery("iaq", "Indoor air quality", "{{ value_json.sensor.iaq }}", "IAQ");
    discovery("eco2", "CO₂ equivalent", "{{ value_json.sensor.eco2_ppm }}", "ppm");
    discovery("wifi_rssi", "Wi-Fi RSSI", "{{ value_json.wifi.rssi_dbm }}", "dBm", "signal_strength");
    discovery("free_heap", "Free heap", "{{ value_json.system.free_heap_bytes }}", "B", "data_size");
    discovery("uptime", "Uptime", "{{ value_json.system.uptime_s }}", "s", "duration", "total_increasing");
    discovery("internal_temperature", "ESP32 internal temperature", "{{ value_json.system.internal_temperature_c }}", "°C", "temperature");
}
bool connect() {
    lastConnectMs = millis();
    String availability = topic("availability");
    String clientId = String(Config::HOSTNAME) + "-" + String(static_cast<uint32_t>(ESP.getEfuseMac()), HEX);
    if (!mqtt.connect(clientId.c_str(), MQTT_USERNAME, MQTT_PASSWORD, availability.c_str(), 0, true, "offline")) {
        Serial.printf("MQTT connection to %s failed (%d)\n", MQTT_HOST, mqtt.state()); return false;
    }
    mqtt.publish(availability.c_str(), "online", true);
    publishDiscovery();
    Serial.printf("MQTT connected to %s\n", MQTT_HOST);
    return true;
}
}
namespace MqttManager {
void begin() { mqtt.setServer(MQTT_HOST, MQTT_PORT); mqtt.setBufferSize(3072); mqtt.setKeepAlive(30); }
void process() {
    if (!Connectivity::connected()) return;
    if (!mqtt.connected()) { if (millis() - lastConnectMs >= Config::MQTT_RETRY_INTERVAL_MS) connect(); return; }
    mqtt.loop();
    if (millis() - lastPublishMs >= Config::MQTT_PUBLISH_INTERVAL_MS) {
        lastPublishMs = millis(); String state = StatusJson::build(); mqtt.publish(topic("state").c_str(), state.c_str(), true);
    }
}
bool connected() { return mqtt.connected(); }
}

