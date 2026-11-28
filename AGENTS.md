# Repository Guide

## Purpose

This PlatformIO/Arduino firmware targets a Seeed Studio XIAO ESP32-C6 connected to an M5Stack Unit ENV-Pro (BME688). It reads raw environmental data, serves a local dashboard and JSON API, and publishes MQTT discovery/state for Home Assistant.

## Build and Device Workflow

- Build: `pio run`
- Upload: `pio run --target upload`
- Find ports: `pio device list`; monitor: `pio device monitor` (115200 baud).
- Never commit `.pio/`, IDE state, or credential files.
- Hardware-dependent changes need a device test; a successful compile is not enough.

## Hardware Contract

- Board: XIAO ESP32-C6 (`seeed_xiao_esp32c6`).
- ENV-Pro: SDA D4/GPIO22, SCL D5/GPIO23, 5V, GND.
- External antenna: GPIO3 LOW enables RF-switch control; GPIO14 HIGH selects U.FL.
- Pins and intervals belong in `include/config.h`.
- Never connect the 5V line directly to an ADC; use a resistor divider.

## Configuration and Secrets

- Copy `include/secrets.example.h` to root `secrets.h`; it is gitignored.
- Never print, commit, or duplicate credentials.
- MQTT normally uses `homeassistant.local`; `.local` requires working mDNS across the LAN/VLAN.

## Source and Change Guidelines

- `main.cpp`: startup/antenna/load; `sensor_manager.cpp`: BME688; `network_manager.cpp`: Wi-Fi/mDNS; `mqtt_manager.cpp`: HA MQTT; `web_server.cpp`/`web_page.h`: UI; `status_json.cpp`: shared telemetry.
- Keep the loop responsive and browser assets embedded.
- Preserve retained discovery, state, and availability topics unless migration is documented.
- The `esp32_wroom_32u` environment uses public Bosch BSEC2 for IAQ and CO₂ equivalent. Its I²C pins are GPIO21/GPIO22 and its external antenna connector needs no GPIO control.
- For the optional XIAO BSEC3 build, keep the Bosch SDK local in the ignored `bsec-sdk/` directory.
- Loop load is application-handler busy time, not total RTOS/radio CPU utilization.
- After changes run `pio run`; on hardware check serial, `/api/status`, UI, reconnects, and HA entities.

## Interfaces

- `GET /`, `GET /api/status`, `GET /healthz`
- State: `homeassistant/air_quality_monitor/state`
- Availability: `homeassistant/air_quality_monitor/availability`
- Discovery: `homeassistant/sensor/air_quality_monitor/+/config`

