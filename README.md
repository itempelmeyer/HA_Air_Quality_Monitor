# Home Assistant Air Quality Monitor

Self-hosted air-quality and device-health monitor for an **M5Stack Unit ENV-Pro (BME688)** with a **Seeed Studio XIAO ESP32-C6** or **ESP32-WROOM-32U DevKitC**. It serves a local dashboard, graphs readings in the browser, exposes JSON telemetry, and creates sensors automatically in Home Assistant over MQTT.

## What it reports

- Temperature, relative humidity, atmospheric pressure, and raw gas resistance
- Wi-Fi SSID, IP address, channel, and RSSI
- Uptime, heap health, CPU frequency, application-loop load, chip temperature, and reset reason
- Sensor/read, Wi-Fi, and low-heap faults
- Optional measured sensor voltage when an external ADC divider is fitted

The default build reports raw gas resistance. The optional BSEC3 build adds the Bosch indoor air quality index and CO₂ equivalent estimate in ppm.

### HiLetgo DevKitC with ESP32-WROOM-32U

Use `pio run -e esp32_wroom_32u` to build, or append `-t upload` to flash. This target uses Bosch's public Arduino BSEC2 package under its license terms. The build downloads it through PlatformIO.

| ENV-Pro Port A | DevKitC pin |
|---|---|
| Black / GND | GND |
| Red / 5V | 5V |
| Yellow / SDA | IO21 |
| White / SCL | IO22 |

Connect the 2.4 GHz antenna to the module before powering the board. The 32U routes RF to its external connector and needs no switch configuration.

### Enable IAQ and CO₂ equivalent on XIAO ESP32-C6

1. Review Bosch's license and obtain the BSEC 3.3 SDK from the [Bosch software page](https://www.bosch-sensortec.com/en/software-tools/software/bme688-and-bme690-software).
2. Create `bsec-sdk/` at the repository root. Copy the matching IAQ SDK headers, including `bsec_interface.h` and `bsec_datatypes.h`, and the RISC-V IAQ archive `libalgobsec.a` from `release_bin/IAQ/bin/esp/esp32_c2c3/` into that directory. Git ignores this directory.
3. Build with `pio run -e seeed_xiao_esp32c6_bsec`. Upload that same environment when ready.

The dashboard and MQTT state use `sensor.iaq`, `sensor.eco2_ppm`, and `sensor.iaq_accuracy`. Missing outputs are JSON `null`. BSEC learns the baseline during operation. Calibration starts over after reboot in this build. CO₂ equivalent is an estimate derived from the gas sensor response.

## Hardware and wiring

The table below is for the default XIAO ESP32-C6 environment. Use the separate DevKitC wiring table above for the WROOM-32U.

| ENV-Pro Port A | XIAO ESP32-C6 | Purpose |
|---|---|---|
| Black / GND | GND | Ground |
| Red / 5V | 5V | Sensor module supply |
| Yellow / SDA | D4 / GPIO22 | I2C data |
| White / SCL | D5 / GPIO23 | I2C clock |

The ENV-Pro contains its own 5 V-to-3.3 V regulation and I2C interface circuitry.

### External Wi-Fi antenna

At boot the firmware drives GPIO3 LOW to enable XIAO RF-switch control and GPIO14 HIGH to select U.FL. Attach a compatible 2.4 GHz antenna before powering the device. Set `USE_EXTERNAL_ANTENNA` to `false` in `include/config.h` to use the onboard ceramic antenna. These GPIO meanings are XIAO-specific.

### Sensor voltage telemetry

The four-wire I2C connection cannot measure its own 5 V supply. The dashboard shows `not instrumented` until a resistor divider is connected to an ADC-capable pin and these settings are updated:

```cpp
constexpr int SENSOR_VOLTAGE_ADC_PIN = /* chosen ADC GPIO */;
constexpr float SENSOR_VOLTAGE_DIVIDER_RATIO = /* (Rtop + Rbottom) / Rbottom */;
```

Never apply 5 V directly to an ESP32-C6 GPIO. Verify the divided maximum is within the board's ADC range.

## Setup

1. Install PlatformIO in VS Code or its CLI.
2. Copy `include/secrets.example.h` to `secrets.h` in the repository root.
3. Enter Wi-Fi and MQTT credentials. Keep `MQTT_HOST` as `homeassistant.local` when the broker runs on Home Assistant and mDNS works on the LAN.
4. Connect the ENV-Pro using the table and attach the external antenna.
5. Build, upload, and monitor:

   ```sh
   pio run
   pio run --target upload
   pio device monitor
   ```

6. Open `http://air-quality-monitor.local`. The IP printed on serial is a fallback when a client cannot resolve mDNS.

The firmware reconnects Wi-Fi and MQTT without rebooting. `.local` resolution requires multicast DNS between the ESP32, Home Assistant, and browser; guest/client-isolated networks often block it.

## Home Assistant

Configure an MQTT broker (commonly the Mosquitto add-on), enable Home Assistant's MQTT integration, and use the same broker credentials in `secrets.h`. The monitor publishes retained MQTT Discovery documents and creates these entities under one **Air Quality Monitor** device:

- Temperature, humidity, pressure, and gas resistance
- Wi-Fi RSSI
- Free heap, uptime, and ESP32 internal temperature

State is retained at `homeassistant/air_quality_monitor/state`; availability is retained at `homeassistant/air_quality_monitor/availability`. If `homeassistant.local` does not resolve from the device VLAN, use the broker's reserved IP or normal DNS hostname in `MQTT_HOST`.

## Dashboard and API

The page is embedded in firmware—no cloud or CDN is required. It polls every three seconds and retains 120 samples for a session-local graph. Browser history resets on reload; use Home Assistant for durable history.

| Method | Path | Description |
|---|---|---|
| GET | `/` | Live dashboard and graph |
| GET | `/api/status` | Sensor, Wi-Fi, health, and fault JSON |
| GET | `/healthz` | Lightweight liveness response |

“Loop load” is time spent in this firmware's main-loop handlers, useful for finding blocking application work. It is not whole-chip utilization because radio/RTOS background tasks are excluded. Chip temperature is silicon temperature, not ambient. The ESP32 has no direct board-power measurement.

## Firmware updates over Wi-Fi

Set `OTA_USERNAME` and `OTA_PASSWORD` in the ignored root `secrets.h` using
`include/secrets.example.h` as a template, then flash once over USB. The
dashboard shows the installed version and links to **Update firmware**. Select
the `firmware.bin` for the same environment that is installed:

- XIAO ESP32-C6: `.pio/build/seeed_xiao_esp32c6/firmware.bin`
- ESP32-WROOM-32U: `.pio/build/esp32_wroom_32u/firmware.bin`
- XIAO BSEC3: `.pio/build/seeed_xiao_esp32c6_bsec/firmware.bin`

Set `AIR_QUALITY_FIRMWARE_VERSION` in `include/config.h` before a release. The
browser and device validate the embedded product/board descriptor, and the
device validates the complete ESP image before changing boot slots. This is a
compatibility check, not cryptographic proof of origin.

New firmware boots as a 45-second trial and is confirmed only after five
seconds, Wi-Fi connectivity, and a fresh valid BME688 sample. A reset or trial
timeout before confirmation rolls back when a previous slot is available. The
updater uses HTTP Basic authentication over plain HTTP; expose it only on a
trusted LAN and retain USB access for recovery.

## Project layout

```text
include/                  Interfaces, config, embedded dashboard
src/                      Sensor, network, MQTT, HTTP, telemetry
platformio.ini            XIAO ESP32-C6 build and dependencies
secrets.h                 Local credentials (gitignored)
include/secrets.example.h Credential template
AGENTS.md                 Maintainer/agent conventions
```

## Troubleshooting

- **BME688 not found:** verify SDA/SCL, 5 V, ground, and address `0x77`.
- **Web hostname fails:** use the serial-reported IP and check mDNS/UDP 5353.
- **MQTT name fails:** test `homeassistant.local` from the device VLAN or use a reserved IP.
- **Poor RSSI:** confirm the U.FL antenna is seated and designed for 2.4 GHz.
- **IAQ or CO₂ equivalent unavailable:** check that you uploaded the BSEC-enabled environment for your board and look for BSEC errors in the serial log.

## References

- [Seeed XIAO ESP32-C6 pinout and antenna switch](https://wiki.seeedstudio.com/xiao_esp32c6_getting_started/)
- [M5Stack Unit ENV-Pro](https://docs.m5stack.com/en/unit/Unit_ENV-Pro)
- [Bosch BME68x Arduino library](https://github.com/boschsensortec/Bosch-BME68x-Library)
