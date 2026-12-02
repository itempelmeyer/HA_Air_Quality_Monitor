#pragma once
#include <Arduino.h>

#define AIR_QUALITY_FIRMWARE_VERSION "1.0.2"

namespace Config {
constexpr char HOSTNAME[] = "air-quality-monitor";
constexpr char DEVICE_NAME[] = "Air Quality Monitor";
constexpr char MQTT_BASE_TOPIC[] = "homeassistant/air_quality_monitor";
#if defined(CONFIG_IDF_TARGET_ESP32)
constexpr int I2C_SDA_PIN = 21;
constexpr int I2C_SCL_PIN = 22;
#else
// Seeed Studio XIAO ESP32-C6 pin mapping.
constexpr int I2C_SDA_PIN = 22;  // D4
constexpr int I2C_SCL_PIN = 23;  // D5
#endif
constexpr uint32_t I2C_FREQUENCY_HZ = 100000;
constexpr uint8_t BME688_ADDRESS = 0x77;
// Added to the reported station pressure. Use a reference at the same elevation.
constexpr float PRESSURE_OFFSET_HPA = 257.0f;
// GPIO3 LOW enables RF switch control; GPIO14 HIGH selects U.FL.
constexpr int ANTENNA_SWITCH_ENABLE_PIN = 3;
constexpr int ANTENNA_SELECT_PIN = 14;
constexpr bool USE_EXTERNAL_ANTENNA = true;
constexpr uint32_t SENSOR_INTERVAL_MS = 3000;
constexpr uint32_t MQTT_PUBLISH_INTERVAL_MS = 10000;
constexpr uint32_t WIFI_RETRY_INTERVAL_MS = 15000;
constexpr uint32_t MQTT_RETRY_INTERVAL_MS = 5000;
// Voltage measurement needs an external divider. Never connect 5 V to GPIO.
constexpr int SENSOR_VOLTAGE_ADC_PIN = -1;
constexpr float SENSOR_VOLTAGE_DIVIDER_RATIO = 2.0f;
}

