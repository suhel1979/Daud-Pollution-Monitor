# Daud Pollution Monitor

**Know what you're breathing.**

Build your own smart air-quality monitor around the Sensirion SEN66 and a
4.3-inch capacitive touchscreen. Designed by Suhel Daud for a standalone,
customizable monitor that works without Wi-Fi, with optional outdoor data and
smart-home integration.

![Firmware preview (illustrative readings)](docs/dashboard-preview.png)

## Download and build

**[Download firmware v1.6](downloads/Daud_Pollution_Monitor_v1.6.zip?raw=true)**

[Previous firmware v1.5](downloads/Daud_Pollution_Monitor_v1.5.zip?raw=true)

Extract the ZIP, keep the complete **DaudAirMonitor** folder together, and
open `DaudAirMonitor.ino` in Arduino IDE. No programming is necessary.

Read the [installation and user instructions](DaudAirMonitor/START_HERE.txt)
before wiring or flashing. The 3D-printable enclosure is distributed separately
through the author's MakerWorld project.

## Features

- Live PM1.0, PM2.5, PM4.0, PM10, CO₂, temperature, humidity, VOC and NOx indices
- Large indoor AQI dashboard with Indian (CPCB) and US (EPA) calculations
- Color-coded indicators, steady red indoor AQI, flashing individual indoor sensor warnings, and 24-hour trend graphs
- Optional WAQI, data.gov.in/CPCB and Open-Meteo outdoor AQI
- Wi-Fi, local password-protected dashboard and Apple Home/Matter are opt-in
- Configurable display brightness, sleep, night schedule and bedside clock
- PIN-protected touchscreen settings and half-second dashboard presses

## What's new in v1.6

- If configured home Wi-Fi is unexpectedly lost, the outdoor panel is held for
  up to five minutes and then hidden. Indoor monitoring continues; the outdoor
  panel returns when Wi-Fi reconnects. Manually disabling Wi-Fi hides it
  immediately.
- Hold actionable main-screen icons and readings for at least 0.5 seconds to
  navigate. The main-screen clock is display-only.
- Settings requires a four-digit PIN (initial PIN **1234**). Change it in
  **Settings → Device → Settings PIN**; it persists across restarts.
  The touchscreen PIN is separate from the browser password.
- Red or more severe indoor AQI stays solid red. Individual elevated indoor
  sensor cards continue blinking; outdoor readings do not blink.
- Trends retain up to 24 hours of one-minute averages in RAM (displayed as
  five-minute bins). History starts fresh on restart or power loss.

The Arduino IDE configuration is unchanged from v1.5. Keep **Erase All Flash
Before Upload** disabled to retain saved preferences. Host simulations passed;
hardware flashing and live-device verification remain the user's next step.

## Required hardware

| Part | Details |
|---|---|
| Display/controller | **Original Waveshare ESP32-S3-Touch-LCD-4.3**, 800 × 480, N16R8 (16 MB flash, 8 MB OPI PSRAM) |
| Sensor | Sensirion SEN66, six-pin I²C interface |
| Sensor power | Regulated 3.3 V supply rated for at least 350 mA peak (500 mA or more recommended) |
| Cables | Waveshare four-pin I²C lead, SEN6x six-pin harness, USB-C data/power cable, secure insulated wiring |
| Enclosure | 3D-printable design available separately on MakerWorld |

**Important:** The Waveshare board includes the ESP32-S3. You do not need a
separate ESP32. This firmware targets the original 4.3-inch board, not the
4.3B/4.3C models.

### Connections

Disconnect all power and verify the sensor connector numbering with the
manufacturer's drawing before wiring.

| Source | SEN66 |
|---|---|
| Regulated 3.3 V | Pin 1 (VDD) |
| Common ground (board and regulator) | Pin 2 (GND) |
| Waveshare GPIO8 (SDA) | Pin 3 (SDA) |
| Waveshare GPIO9 (SCL) | Pin 4 (SCL) |

Leave SEN66 pins 5 and 6 unconnected. Insulate the Waveshare I²C VCC wire;
do not connect it to the sensor power pin. **Never apply 5 V to SEN66 VDD.**

## Arduino IDE setup

1. Install [Arduino IDE 2.x](https://www.arduino.cc/en/software).
2. Add the following Boards Manager URL to Preferences:

   `https://espressif.github.io/arduino-esp32/package_esp32_index.json`
3. Install **esp32 by Espressif Systems, version 4.0.0**.
4. Open `DaudAirMonitor/DaudAirMonitor.ino` using the supplied folder structure.
5. Select the following options under Tools.

| Setting | Value |
|---|---|
| Board | ESP32S3 Dev Module |
| Flash Size | 16MB (128Mb) |
| PSRAM | OPI PSRAM |
| Partition Scheme | Custom if listed; use the included partitions.csv |
| USB CDC On Boot | Disabled |
| Upload Mode | UART0 / Hardware CDC, if shown |
| Upload Speed | 115200 |
| Erase All Flash Before Upload | Disabled (preserves your settings on upgrades) |
| Port | The connected board's USB-C UART port |

6. Verify and upload. If needed, open Serial Monitor at 115200 baud.

## Outdoor data and privacy

Indoor monitoring works without an internet connection. For outdoor data,
turn on Wi-Fi in **Settings → Connectivity**, then use
**Settings → Outdoor Data → API Keys**.

- [Get a WAQI token](https://aqicn.org/data-platform/token/).
- [Register for a data.gov.in API key](https://data.gov.in/).
- Open-Meteo is optional and supplies labeled modeled estimates.

Enter your own keys. Firmware v1.6 shows saved keys in full inside the PIN-protected
physical settings so that you can verify and edit them. Change the default PIN
and keep the unit physically secure
and do not share screenshots containing keys. The local web dashboard does
not return saved key values. Use it only on a trusted private LAN; do not
port-forward its HTTP server.

When CPCB is configured, the outdoor AQI uses the Indian scale independently
of the indoor setting. With only WAQI, both AQI scales use the US calculation.
With no API keys and modeled AQI disabled, only indoor data is displayed.
See the [complete user instructions](DaudAirMonitor/START_HERE.txt) for other
settings and troubleshooting.

## License and credits

Designed by Suhel Daud. Original project material is provided for personal,
non-commercial use. See [LICENSE](LICENSE) and
[third-party notices](THIRD_PARTY_NOTICES.md). The 3D enclosure has its own
distribution terms.

This is a DIY personal environmental monitor, not a certified regulatory,
medical, or emergency safety instrument. The AQI estimate and outdoor feeds
may differ from official reporting.
