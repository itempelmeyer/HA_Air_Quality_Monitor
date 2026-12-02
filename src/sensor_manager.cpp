#include "sensor_manager.h"
#include "app_state.h"
#include "config.h"
#include <Wire.h>
#include <bme68xLibrary.h>
#ifdef ENABLE_BSEC2
#include <bsec2.h>
#endif
#ifdef ENABLE_BSEC3
#include <esp_timer.h>
extern "C" {
#include <bsec_interface.h>
}
#endif

namespace {
Bme68x bme;
constexpr uint16_t HEATER_DURATION_MS = 100;
uint32_t lastReadMs = 0;
SensorReadings readings;
#ifdef ENABLE_BSEC2
Bsec2 bsec;
#endif
#ifdef ENABLE_BSEC3
uint8_t *bsecInstance = nullptr;
bsec_bme_settings_t settings{};

bool startBsec() {
    bsecInstance = static_cast<uint8_t *>(calloc(1, bsec_get_instance_size()));
    if (!bsecInstance) return false;

    auto status = bsec_init(bsecInstance);
    if (status == BSEC_OK) {
        bsec_sensor_configuration_t requested[] = {
            {BSEC_SAMPLE_RATE_LP, BSEC_OUTPUT_IAQ},
            {BSEC_SAMPLE_RATE_LP, BSEC_OUTPUT_CO2_EQUIVALENT},
        };
        bsec_sensor_configuration_t required[BSEC_MAX_PHYSICAL_SENSOR]{};
        uint8_t count = BSEC_MAX_PHYSICAL_SENSOR;
        status = bsec_update_subscription(bsecInstance, requested, 2, required, &count);
    }
    if (status == BSEC_OK) return true;
    Serial.printf("BSEC initialization failed (%d)\n", static_cast<int>(status));
    free(bsecInstance);
    bsecInstance = nullptr;
    return false;
}

void processAirQuality(const bme68xData &data, int64_t timestamp) {
    readings.iaq = NAN;
    readings.eco2Ppm = NAN;
    readings.iaqAccuracy = -1;
    if (!(data.status & BME68X_GASM_VALID_MSK)) return;

    bsec_input_t inputs[BSEC_MAX_PHYSICAL_SENSOR]{};
    uint8_t count = 0;
    auto add = [&](uint8_t id, float value) {
        if (!(settings.process_data & (1UL << (id - 1)))) return;
        auto &input = inputs[count++];
        input.sensor_id = id;
        input.signal = value;
        input.time_stamp = timestamp;
    };
    add(BSEC_INPUT_TEMPERATURE, data.temperature);
    add(BSEC_INPUT_HUMIDITY, data.humidity);
    add(BSEC_INPUT_PRESSURE, data.pressure);
    add(BSEC_INPUT_GASRESISTOR, data.gas_resistance);
    add(BSEC_INPUT_PROFILE_PART, 0);
    add(BSEC_INPUT_HEATSOURCE, 0);
    if (!count) return;

    bsec_output_t outputs[BSEC_NUMBER_OUTPUTS]{};
    uint8_t outputCount = BSEC_NUMBER_OUTPUTS;
    const auto status = bsec_do_steps(bsecInstance, inputs, count, outputs, &outputCount);
    if (status < BSEC_OK) {
        Serial.printf("BSEC processing failed (%d)\n", static_cast<int>(status));
        return;
    }
    for (uint8_t i = 0; i < outputCount; ++i) {
        const auto &output = outputs[i];
        if (output.sensor_id == BSEC_OUTPUT_IAQ) {
            readings.iaq = output.signal;
            readings.iaqAccuracy = output.accuracy;
        } else if (output.sensor_id == BSEC_OUTPUT_CO2_EQUIVALENT) {
            readings.eco2Ppm = output.signal;
        }
    }
}
#endif
float readSupplyVoltage() {
    if (Config::SENSOR_VOLTAGE_ADC_PIN < 0) return NAN;
    return (analogReadMilliVolts(Config::SENSOR_VOLTAGE_ADC_PIN) / 1000.0f) * Config::SENSOR_VOLTAGE_DIVIDER_RATIO;
}
void publishError(const String &message) {
    readings.dataValid = false;
    readings.lastError = message;
    AppState::setSensor(readings);
    Serial.println("BME688: " + message);
}

void publishSample(const bme68xData &data, float pressureHpa) {
    readings.temperatureC = data.temperature;
    readings.humidityPct = data.humidity;
    readings.pressureHpa = pressureHpa + Config::PRESSURE_OFFSET_HPA;
    readings.gasResistanceKohm = data.gas_resistance / 1000.0f;
    readings.supplyVoltage = readSupplyVoltage();
    readings.dataValid = true;
    readings.lastError = "";
    readings.sampleCount++;
    readings.lastSampleMs = millis();
    AppState::setSensor(readings);
}

#ifdef ENABLE_BSEC2
void onBsecSample(const bme68xData data, const bsecOutputs outputs, const Bsec2) {
    readings.iaq = NAN;
    readings.eco2Ppm = NAN;
    readings.iaqAccuracy = -1;
    for (uint8_t i = 0; i < outputs.nOutputs; ++i) {
        const auto &output = outputs.output[i];
        if (output.sensor_id == BSEC_OUTPUT_IAQ) {
            readings.iaq = output.signal;
            readings.iaqAccuracy = output.accuracy;
        } else if (output.sensor_id == BSEC_OUTPUT_CO2_EQUIVALENT) {
            readings.eco2Ppm = output.signal;
        }
    }
    // The BSEC2 Arduino wrapper converts callback pressure to hPa.
    publishSample(data, data.pressure);
}

bool startBsec2() {
    // ENV-Pro regulates its 5 V input to 3.3 V at the BME688.
    static const uint8_t lpConfig[BSEC_MAX_PROPERTY_BLOB_SIZE] = {
#include <config/bme688/bme688_sel_33v_3s_28d/bsec_selectivity.txt>
    };
    bsecSensor outputs[] = {BSEC_OUTPUT_IAQ, BSEC_OUTPUT_CO2_EQUIVALENT};
    if (!bsec.begin(Config::BME688_ADDRESS, Wire) ||
        !bsec.setConfig(lpConfig) ||
        !bsec.updateSubscription(outputs, sizeof(outputs) / sizeof(outputs[0]), BSEC_SAMPLE_RATE_LP)) {
        Serial.printf("BSEC2 initialization failed (BSEC %d, sensor %d)\n",
                      static_cast<int>(bsec.status), static_cast<int>(bsec.sensor.status));
        return false;
    }
    bsec.attachCallback(onBsecSample);
    Serial.println("BSEC2 ready (BME688 LP, 3 s)");
    return true;
}
#endif
}
namespace SensorManager {
void begin() {
    Wire.begin(Config::I2C_SDA_PIN, Config::I2C_SCL_PIN, Config::I2C_FREQUENCY_HZ);
#ifdef ENABLE_BSEC2
    readings.bsecReady = startBsec2();
    if (readings.bsecReady) {
        readings.connected = true;
        AppState::setSensor(readings);
        return;
    }
#endif
    bme.begin(Config::BME688_ADDRESS, Wire);
    if (bme.checkStatus() == BME68X_ERROR) {
        publishError("initialization failed: " + bme.statusString());
        return;
    }
    readings.connected = true;
    bme.setTPH();
    bme.setHeaterProf(300, HEATER_DURATION_MS);
#ifdef ENABLE_BSEC3
    readings.bsecReady = startBsec();
    if (!readings.bsecReady) Serial.println("BSEC unavailable; using raw measurements");
#endif
    AppState::setSensor(readings);
    Serial.printf("BME688 ready at I2C address 0x%02X\n", Config::BME688_ADDRESS);
}
void process() {
    if (!readings.connected) return;
#ifdef ENABLE_BSEC2
    if (readings.bsecReady) {
        if (!bsec.run() && readings.lastError.isEmpty()) {
            publishError("BSEC2 sampling failed (BSEC " + String(static_cast<int>(bsec.status)) +
                         ", sensor " + String(static_cast<int>(bsec.sensor.status)) + ")");
        }
        return;
    }
#endif
    uint16_t heaterDurationMs = HEATER_DURATION_MS;
#ifdef ENABLE_BSEC3
    const int64_t timestamp = esp_timer_get_time() * 1000;
    if (bsecInstance) {
        if (timestamp < settings.next_call) return;
        const auto status = bsec_sensor_control(bsecInstance, timestamp, &settings);
        if (status < BSEC_OK) {
            settings.next_call = timestamp + 3000000000LL;
            publishError("BSEC sensor control failed (" + String(static_cast<int>(status)) + ")");
            return;
        }
        if (!settings.trigger_measurement) return;
        if (settings.op_mode != BME68X_FORCED_MODE) {
            publishError("BSEC requested an unsupported measurement mode");
            return;
        }
        bme.setTPH(settings.temperature_oversampling, settings.pressure_oversampling,
                   settings.humidity_oversampling);
        heaterDurationMs = settings.heater_duration;
        bme.setHeaterProf(settings.heater_temperature, heaterDurationMs);
    } else
#endif
    {
        if (millis() - lastReadMs < Config::SENSOR_INTERVAL_MS) return;
        lastReadMs = millis();
    }
    bme68xData data{};
    bme.setOpMode(BME68X_FORCED_MODE);
    const uint32_t conversionUs = bme.getMeasDur();
    delay(heaterDurationMs + (conversionUs + 999) / 1000);
    if (!bme.fetchData()) {
        publishError("no fresh sample (Bosch status " + String(bme.status) + ")");
        return;
    }
    bme.getData(data);
#ifdef ENABLE_BSEC3
    if (bsecInstance) processAirQuality(data, timestamp);
#endif
    publishSample(data, data.pressure / 100.0f);
}
}

