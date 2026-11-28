#include "app_state.h"
namespace {
SensorReadings currentSensor;
float currentLoopLoadPct = 0.0f;
portMUX_TYPE stateMux = portMUX_INITIALIZER_UNLOCKED;
}
namespace AppState {
SensorReadings sensor() {
    portENTER_CRITICAL(&stateMux);
    SensorReadings copy = currentSensor;
    portEXIT_CRITICAL(&stateMux);
    return copy;
}
void setSensor(const SensorReadings &value) {
    portENTER_CRITICAL(&stateMux);
    currentSensor = value;
    portEXIT_CRITICAL(&stateMux);
}
float loopLoadPct() { return currentLoopLoadPct; }
void setLoopLoadPct(float value) { currentLoopLoadPct = value; }
}

