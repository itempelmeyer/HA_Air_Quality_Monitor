#pragma once

#include <esp_app_desc.h>
#include <esp_app_format.h>

namespace FirmwareInfo {
constexpr size_t ProductCapacity = 32;
constexpr size_t VersionCapacity = 32;

struct Descriptor {
    char product[ProductCapacity];
    char version[VersionCapacity];
};

// ESP-IDF places this custom descriptor immediately after esp_app_desc_t.
constexpr size_t ImageOffset = sizeof(esp_image_header_t) +
                               sizeof(esp_image_segment_header_t) + sizeof(esp_app_desc_t);
extern "C" const Descriptor air_quality_firmware_descriptor;

const Descriptor& current();
bool readImageVersion(const uint8_t* data, size_t length, char (&version)[VersionCapacity]);
void beginTrial();
void checkTrial();
bool trialPending();
}
