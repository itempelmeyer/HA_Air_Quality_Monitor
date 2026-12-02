#include "firmware_info.h"
#include "app_state.h"
#include "config.h"
#include "network_manager.h"
#include <Arduino.h>
#include <cstring>
#include <esp_ota_ops.h>
#include <esp_timer.h>

#if !CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE
#error "Air Quality Monitor OTA requires ESP-IDF bootloader rollback support"
#endif

// Keep Arduino startup from confirming a trial image before our health checks.
extern "C" bool verifyRollbackLater() { return true; }

namespace {
#if defined(CONFIG_IDF_TARGET_ESP32C6)
constexpr char Product[] = "HA-Air-Quality-XIAO-C6";
constexpr uint16_t ChipId = ESP_CHIP_ID_ESP32C6;
#elif defined(CONFIG_IDF_TARGET_ESP32)
constexpr char Product[] = "HA-Air-Quality-WROOM32";
constexpr uint16_t ChipId = ESP_CHIP_ID_ESP32;
#else
#error "Unsupported OTA target"
#endif

constexpr FirmwareInfo::Descriptor makeDescriptor() {
    FirmwareInfo::Descriptor descriptor{};
    constexpr char version[] = AIR_QUALITY_FIRMWARE_VERSION;
    static_assert(sizeof(Product) <= FirmwareInfo::ProductCapacity, "Firmware product is too long");
    static_assert(sizeof(version) <= FirmwareInfo::VersionCapacity, "Firmware version is too long");
    for (size_t i = 0; i < sizeof(Product); ++i) descriptor.product[i] = Product[i];
    for (size_t i = 0; i < sizeof(version); ++i) descriptor.version[i] = version[i];
    return descriptor;
}

esp_timer_handle_t trialTimer = nullptr;
uint32_t trialStarted = 0;
bool pending = false;

void restartTrial(void*) {
    // Resetting PENDING_VERIFY makes the bootloader select the last good slot.
    esp_restart();
}
}

extern "C" {
__attribute__((section(".rodata_custom_desc"), used))
extern const FirmwareInfo::Descriptor air_quality_firmware_descriptor = makeDescriptor();
}

namespace FirmwareInfo {
const Descriptor& current() { return air_quality_firmware_descriptor; }

bool readImageVersion(const uint8_t* data, size_t length, char (&version)[VersionCapacity]) {
    if (length < ImageOffset + sizeof(Descriptor)) return false;
    esp_image_header_t header;
    memcpy(&header, data, sizeof(header));
    if (header.magic != ESP_IMAGE_HEADER_MAGIC || header.chip_id != ChipId) return false;

    uint32_t appMagic;
    memcpy(&appMagic, data + sizeof(esp_image_header_t) + sizeof(esp_image_segment_header_t), sizeof(appMagic));
    if (appMagic != ESP_APP_DESC_MAGIC_WORD) return false;

    Descriptor candidate;
    memcpy(&candidate, data + ImageOffset, sizeof(candidate));
    if (memcmp(candidate.product, Product, sizeof(Product)) != 0) return false;
    for (size_t i = sizeof(Product); i < ProductCapacity; ++i) {
        if (candidate.product[i] != '\0') return false;
    }
    const auto end = static_cast<const char*>(memchr(candidate.version, '\0', VersionCapacity));
    if (!end || end == candidate.version) return false;
    for (auto c = candidate.version; c != end; ++c) {
        if ((*c < '0' || *c > '9') && *c != '.' && *c != '-' &&
            (*c < 'a' || *c > 'z') && (*c < 'A' || *c > 'Z')) return false;
    }
    memcpy(version, candidate.version, VersionCapacity);
    return true;
}

void beginTrial() {
    esp_ota_img_states_t state;
    if (esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) != ESP_OK ||
        state != ESP_OTA_IMG_PENDING_VERIFY) return;
    pending = true;
    trialStarted = millis();
    esp_timer_create_args_t timerArgs{};
    timerArgs.callback = restartTrial;
    timerArgs.name = "ota-trial";
    if (esp_timer_create(&timerArgs, &trialTimer) != ESP_OK ||
        esp_timer_start_once(trialTimer, 45ULL * 1000000) != ESP_OK) esp_restart();
    Serial.println("OTA trial boot: waiting for Wi-Fi and a fresh sensor sample");
}

bool trialPending() { return pending; }

void checkTrial() {
    if (!pending || millis() - trialStarted < 5000 || !Connectivity::connected()) return;
    const auto sensor = AppState::sensor();
    if (!sensor.dataValid || !sensor.sampleCount ||
        millis() - sensor.lastSampleMs > Config::SENSOR_INTERVAL_MS * 2) return;
    if (esp_ota_mark_app_valid_cancel_rollback() != ESP_OK) return;
    esp_timer_stop(trialTimer);
    esp_timer_delete(trialTimer);
    pending = false;
    Serial.println("OTA trial passed; firmware confirmed");
}
}
