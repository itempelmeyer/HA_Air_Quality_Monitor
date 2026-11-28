#pragma once
#include <Arduino.h>

struct SensorReadings {
    float temperatureC = NAN;
    float humidityPct = NAN;
    float pressureHpa = NAN;
    float gasResistanceKohm = NAN;
    float iaq = NAN;
    float eco2Ppm = NAN;
    int iaqAccuracy = -1;
    float supplyVoltage = NAN;
    uint32_t lastSampleMs = 0;
    bool bsecReady = false;
    uint32_t sampleCount = 0;
    bool connected = false;
    bool dataValid = false;
    String lastError;
};
namespace AppState {
SensorReadings sensor();
void setSensor(const SensorReadings &value);
float loopLoadPct();
void setLoopLoadPct(float value);
}

