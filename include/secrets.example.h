#pragma once
// Define both to enable authenticated firmware uploads over the local network.
// #define OTA_USERNAME "Admin"
// #define OTA_PASSWORD "choose-a-unique-password"
// Copy to repository-root secrets.h. Never commit secrets.h.
constexpr char WIFI_SSID[] = "your-wifi-name";
constexpr char WIFI_PASSWORD[] = "your-wifi-password";
constexpr char MQTT_HOST[] = "homeassistant.local";
constexpr unsigned int MQTT_PORT = 1883;
constexpr char MQTT_USERNAME[] = "mqtt-user";
constexpr char MQTT_PASSWORD[] = "mqtt-password";

