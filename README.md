# Rituals Perfume Genie - Custom Firmware

Custom firmware for the Rituals Perfume Genie diffuser (V1 and V2). Replaces the cloud-dependent Rituals firmware with fully local control via Home Assistant.

<p align="center">
  <img src="docs/images/web-interface.png" alt="Web Interface" width="250"/>
  <img src="docs/images/desktop.png" alt="Web Interface on desktop" width="520"/>
</p>

![Version](https://img.shields.io/badge/Version-2.0.3-brightgreen)
![ESP32](https://img.shields.io/badge/ESP32-Tested-blue)
![ESP32-C3](https://img.shields.io/badge/ESP32--C3-Tested-blue)
![ESP8266](https://img.shields.io/badge/ESP8266-Tested-blue)
![PlatformIO](https://img.shields.io/badge/PlatformIO-Build-orange)
![Home Assistant](https://img.shields.io/badge/Home%20Assistant-MQTT-41BDF5)
![License](https://img.shields.io/badge/License-MIT-green)

> **Community tested!** Both ESP8266 (Rituals Genie V1/V2) and ESP32 versions are actively used by the community. Found an issue? [Report it here](https://github.com/martijnrenkema/Rituals-diffuser/issues).

> **NFC reader:** Genies come with either an RC522 or an NXP PN512 NFC reader. Since v2.0.1 both are supported by the same firmware and detected automatically, including reading and writing cartridge usage.

## Features

- **Local Control** - No cloud dependency, works offline
- **Web Interface** - Warm, app-like UI with a blurred background and glass cards, for phone and desktop. Installable on your home screen (see [Install as an app](#install-as-an-app))
- **Home Assistant Integration** - MQTT auto-discovery (MQTT is optional: the web interface works on its own)
- **NFC Scent Detection** - Automatically detects Rituals scent cartridges, with both RC522 and PN512 readers (v2.0.1+)
- **Cartridge Usage** - Minutes at full speed and first-use date per cartridge, in the original Rituals tag format; optionally saved on the cartridge itself (v2.0.0+)
- **Timer Presets** - 30, 60, 90, 120 minutes
- **Auto-Off Failsafe** - Without a timer the fan turns off after 1-4 hours without interaction, so a forgotten diffuser doesn't empty a cartridge (v2.0.0+)
- **Fan Stall Detection** - Warns in the web interface, LED and Home Assistant when the fan gets power but does not turn (v2.0.0+)
- **Interval Mode** - Pulsing mode to save fragrance
- **Night Mode** - Auto-dim LED during configured hours
- **Usage Statistics** - Track total runtime
- **Mesh WiFi Aware** - Joins the strongest access point and roams to a better one when the signal gets weak (v2.0.0+)
- **OTA Updates** - Wireless firmware updates via web interface
- **Auto-Update** - Checks GitHub for new releases, one-click install (ESP32)
- **Self-Healing Filesystem** - An interrupted web interface update never blocks startup; a recovery page lets you upload it again over WiFi (v2.0.0+)
- **RGB LED Status** - Visual feedback for device state
- **Physical Buttons** - Front and rear button support

<p align="center">
  <img src="docs/images/night-mode.png" alt="Night Mode" width="280"/>
  <img src="docs/images/system-logs.png" alt="System Logs" width="280"/>
</p>

## Quick Start

### Option 1: Pre-built Binaries (Easiest)

1. Download the latest release from [Releases](https://github.com/martijnrenkema/Rituals-diffuser/releases)
2. Flash using esptool (see [Installation](#installation))

### Option 2: Build from Source

```bash
# Clone repository
git clone https://github.com/martijnrenkema/Rituals-diffuser.git
cd Rituals-diffuser

# Build for ESP32 (recommended)
pio run -e esp32dev

# Or build for ESP32-C3 SuperMini
pio run -e esp32c3_supermini

# Or build for ESP8266 (original chip)
pio run -e esp8266
```

## Hardware

> **ℹ️ Supported Hardware**
>
> This firmware supports both **Rituals Perfume Genie V1** and **V2** (both contain ESP8266), as well as custom builds with **ESP32** or **ESP32-C3 SuperMini**. Have a different hardware version? Feel free to try and [share your feedback](https://github.com/martijnrenkema/Rituals-diffuser/issues)!

### ESP32 Wiring (Recommended for new builds)

Connect your ESP32 DevKit to the Rituals Genie board:

| ESP32 GPIO | Genie Board | Wire Color | Function |
|------------|-------------|------------|----------|
| GPIO25 | IO4 | Blue | Fan PWM speed control |
| GPIO26 | IO5/TP17 | Yellow | Fan tachometer (RPM) |
| GPIO27 | IO15 | Green | WS2812 RGB LED data |
| GPIO13 | SW2 | - | Front button (Connect) |
| GPIO14 | SW1 | - | Rear button (Reset) |
| GND | GND | Black | Ground |
| 3.3V | 3.3V | Red | Power |

**RC522 NFC Reader (optional):**

| ESP32 GPIO | RC522 Pin | Function |
|------------|-----------|----------|
| GPIO18 | SCK | SPI Clock (VSPI) |
| GPIO23 | MOSI | SPI Data Out |
| GPIO19 | MISO | SPI Data In |
| GPIO16 | SDA/CS | Chip Select |
| GPIO17 | RST | Reset |

> **⚠️ Important: Antenna Placement**
>
> When installing an ESP32 dev board inside the metal housing, position the board so the WiFi antenna points toward the nozzle opening. The metal enclosure acts as a Faraday cage, blocking WiFi signals. The nozzle opening is the only path for the signal to escape.

### ESP8266 Pinout (Genie V1/V2)

| GPIO | Function | Description |
|------|----------|-------------|
| GPIO4 | Fan PWM | Speed control (blue wire) |
| GPIO5 | Fan Tacho | RPM feedback (yellow wire) |
| GPIO15 | LED | WS2812 RGB LED |
| GPIO16 | SW2 | Front/Connect button |
| GPIO3 | SW1 | Rear button (RX pin) |
| GPIO14 | SPI CLK | RC522 SCK (HSPI) |
| GPIO13 | SPI MOSI | RC522 MOSI (HSPI) |
| GPIO12 | SPI MISO | RC522 MISO (HSPI) |
| GPIO0 | RC522 CS | RC522 Chip Select |
| GPIO2 | RC522 RST | RC522 Reset |

> **NFC Reader (RC522 or PN512)**: The Rituals Genie has a built-in NFC reader on the HSPI bus (GPIO12/13/14). Depending on the production batch this is an RC522 or an NXP PN512; the chip is detected automatically at boot.

### ESP32-C3 SuperMini Pinout

Compact alternative to the full ESP32 DevKit. Can be soldered directly to the original ESP8266 pads on the Rituals Genie board. Uses safe GPIO pins (ADC1 only, avoids strapping pins 2, 8, 9).

| GPIO | Function | Description |
|------|----------|-------------|
| GPIO3 | Fan PWM | Speed control (ADC1, safe) |
| GPIO4 | Fan Tacho | RPM feedback (ADC1, interrupt) |
| GPIO10 | LED | WS2812 RGB LED |
| GPIO0 | SW2 | Front/Connect button |
| GPIO1 | SW1 | Rear button |
| GPIO6 | SPI CLK | RC522 SCK |
| GPIO7 | SPI MOSI | RC522 MOSI |
| GPIO20 | SPI MISO | RC522 MISO |
| GPIO5 | RC522 CS | RC522 Chip Select |
| GPIO21 | RC522 RST | RC522 Reset |

> The ESP32-C3 SuperMini has native USB - no USB-to-serial chip needed. Serial output works directly via USB-C.

## Installation

### Step 1: Backup Original Firmware (Important!)

Before flashing, backup the original Rituals firmware:

```bash
# Find your serial port
ls /dev/cu.usbserial-*

# Backup (2MB flash for ESP8266)
esptool.py --port /dev/cu.usbserial-XXXX read_flash 0x00000 0x200000 rituals_backup.bin
```

### Step 2: Flash Firmware

#### Method A: Using PlatformIO (Recommended)

```bash
# For ESP32
pio run -e esp32dev -t upload --upload-port /dev/cu.usbserial-XXXX
pio run -e esp32dev -t uploadfs --upload-port /dev/cu.usbserial-XXXX

# For ESP32-C3 SuperMini (native USB)
pio run -e esp32c3_supermini -t upload --upload-port /dev/cu.usbmodem-XXXX
pio run -e esp32c3_supermini -t uploadfs --upload-port /dev/cu.usbmodem-XXXX

# For ESP8266
pio run -e esp8266 -t upload --upload-port /dev/cu.usbserial-XXXX
pio run -e esp8266 -t uploadfs --upload-port /dev/cu.usbserial-XXXX
```

#### Method B: Using esptool (Pre-built binaries)

> **⚠️ You must flash TWO files: firmware + filesystem (web interface)**
>
> | Chip | File | Address |
> |------|------|---------|
> | ESP8266 | `firmware_esp8266.bin` | `0x0` |
> | ESP8266 | `littlefs_esp8266.bin` | `0x1E0000` |
> | ESP32 | `firmware_esp32.bin` | `0x10000` |
> | ESP32 | `spiffs_esp32.bin` | `0x3D0000` |
> | ESP32-C3 | `firmware_esp32c3.bin` | `0x10000` |
> | ESP32-C3 | `spiffs_esp32c3.bin` | `0x3D0000` |
>
> **New ESP32 or ESP32-C3 board?** Use Method A for the first flash. It also writes the bootloader and the partition table this firmware needs; the release files don't contain those.
>
> **Web flashers don't work!** Tools like ESPHome Flasher only flash to one address. Use `esptool.py` instead.
>
> Install esptool: `pip install esptool` ([Windows/Mac/Linux guide](https://docs.espressif.com/projects/esptool/en/latest/esp32/installation.html))

```bash
# For ESP8266 - flash BOTH files:
esptool.py --port /dev/cu.usbserial-XXXX --chip esp8266 --baud 460800 \
  write_flash 0x0 firmware_esp8266.bin 0x1E0000 littlefs_esp8266.bin

# For ESP32 - flash BOTH files:
esptool.py --port /dev/cu.usbserial-XXXX --chip esp32 --baud 460800 \
  write_flash 0x10000 firmware_esp32.bin 0x3D0000 spiffs_esp32.bin

# For ESP32-C3 - flash BOTH files:
esptool.py --port /dev/cu.usbmodem-XXXX --chip esp32c3 --baud 460800 \
  write_flash 0x10000 firmware_esp32c3.bin 0x3D0000 spiffs_esp32c3.bin
```

You can also flash them separately:
```bash
# ESP8266
esptool.py --port /dev/cu.usbserial-XXXX --chip esp8266 write_flash 0x0 firmware_esp8266.bin
esptool.py --port /dev/cu.usbserial-XXXX --chip esp8266 write_flash 0x1E0000 littlefs_esp8266.bin

# ESP32
esptool.py --port /dev/cu.usbserial-XXXX --chip esp32 write_flash 0x10000 firmware_esp32.bin
esptool.py --port /dev/cu.usbserial-XXXX --chip esp32 write_flash 0x3D0000 spiffs_esp32.bin
```

### Step 3: Initial Setup

1. Power on the device - LED will pulse orange (AP mode)
2. Connect to WiFi network: `Rituals-Diffuser-XXXX`
3. Password: `diffuser123`
4. The setup page may open by itself (v2.0.3+). If it doesn't, open `http://192.168.4.1` in a browser
5. Configure your WiFi credentials
6. Device restarts and connects to your network

### Step 4: Configure MQTT (Optional)

1. Find device IP in your router or use `rituals-diffuser.local`
2. Open web interface
3. Enter MQTT broker settings
4. Device appears automatically in Home Assistant

## Updating Firmware (OTA)

Once installed, you can update wirelessly using one of these methods:

### Method 1: Web Interface (Easiest)

1. Open web interface: `http://rituals-diffuser.local` or device IP
2. Go to **Settings → Firmware**
3. Upload the firmware `.bin` file
4. Upload the web interface (filesystem) `.bin` file
5. Wait for restart

On ESP32 / ESP32-C3 the Firmware page can also install new releases from GitHub with one click. On the ESP8266, uploads go through Safe Update mode, which the Firmware page starts for you.

Settings are kept. Updating the web interface clears the system log, because it is stored on the same filesystem.

If an upload is interrupted (for example by a weak WiFi signal), the diffuser keeps working. A failed firmware upload leaves the current firmware in place; a failed web interface upload shows a recovery page where you can upload the file again.

<p align="center">
  <img src="docs/images/firmware-update.png" alt="Firmware Update" width="300"/>
</p>

### Method 2: PlatformIO OTA (ESP32 / ESP32-C3, Developers)

> **ESP8266:** methods 2 and 3 don't work on this chip, because ArduinoOTA is disabled there to save memory. Use the web interface (Method 1).

After the first serial flash, use OTA for subsequent updates:

```bash
# ESP32 - Firmware
pio run -e esp32_ota -t upload

# ESP32 - Filesystem (SPIFFS)
pio run -e esp32_ota -t uploadfs

# ESP32-C3 - Firmware and filesystem (SPIFFS)
pio run -e esp32c3_ota -t upload
pio run -e esp32c3_ota -t uploadfs
```

**Requirements:**
- Device must be on same network as your computer
- Default hostname: `rituals-diffuser.local`
- Default OTA password: `diffuser-ota` (configurable in web UI → Settings → Passwords)
- OTA port: 3232

> **Note:** OTA updates don't require flash addresses - the ESP framework handles this automatically.

### Method 3: Manual OTA with espota.py (ESP32 / ESP32-C3)

For firmware updates without PlatformIO:

```bash
# Download espota.py from the Arduino ESP32 repository
python espota.py -i <device-ip> -p 3232 -a diffuser-ota -f firmware.bin
```

> **Tip:** For filesystem updates, use the web interface instead - it's easier than espota.py for SPIFFS.

### ESP32 Dual Partition Safety

The ESP32 uses a dual OTA partition scheme for safe updates:

| Partition | Address | Size | Purpose |
|-----------|---------|------|---------|
| app0 (ota_0) | 0x10000 | 1.9MB | OTA slot 0 |
| app1 (ota_1) | 0x1F0000 | 1.9MB | OTA slot 1 |

**How it protects your device:**
1. New firmware is written to the **inactive** partition
2. If write completes successfully, bootloader switches to new partition
3. If update fails mid-write, old partition remains active → **device keeps working**

> **Note:** ESP8266 has a single app partition (no rollback) due to its limited 2MB flash.

## Home Assistant Integration

### MQTT Auto-Discovery

The device automatically appears in Home Assistant when MQTT auto-discovery is enabled. No manual configuration needed!

<p align="center">
  <img src="docs/images/home-assistant.png" alt="Home Assistant MQTT Integration" width="700"/>
</p>

### Entities Created

| Entity | Type | Description |
|--------|------|-------------|
| Diffuser | Fan | On/off, speed 0-100%, timer presets |
| Interval Mode | Switch | Pulsing mode toggle |
| Interval On | Number | On-time (10-120 sec) |
| Interval Off | Number | Off-time (10-120 sec) |
| Time Left | Sensor | Minutes until the fan turns off (timer, or else the auto-off failsafe) |
| Fan RPM | Sensor | Current fan speed |
| Fan Problem | Binary Sensor | Fan should run but is not turning (v2.0.0+) |
| WiFi Signal | Sensor | Signal strength (dBm) |
| Total Runtime | Sensor | Total device runtime (hours) |
| Scent Cartridge | Sensor | Current fragrance name (v1.9.0+) |
| Cartridge Present | Binary Sensor | NFC cartridge detected (v1.9.0+) |
| Cartridge Usage | Sensor | Minutes at full speed of the current cartridge, first-use date as attribute (v2.0.0+) |
| Firmware Version | Sensor | Installed firmware version |
| Latest Version | Sensor | Newest release on GitHub |
| Update Available | Binary Sensor | A newer release is available |

### Timer Presets

- 30 minutes
- 60 minutes
- 90 minutes
- 120 minutes
- Auto: no timer; turns off after the auto-off time (1-4 hours without interaction, default 4)

## Button Controls

### Front Button (SW2 - Connect)
| Action | Function |
|--------|----------|
| Short press | Toggle fan on/off |
| Long press (3s) | Start AP mode for WiFi config |

### Rear Button (SW1 - Cold Reset)
| Action | Function |
|--------|----------|
| Short press (<1s) | Restart device |
| Hold 1s | LED blinks red slowly: factory reset warning. Release now to cancel |
| Hold 5s | LED blinks red fast to confirm, then factory reset (clears all settings) |

## LED Status Indicators

| Color | Pattern | Status |
|-------|---------|--------|
| Red | Blinking | Disconnected / Error / fan not turning |
| Red | Slow blink | Rear button held - factory reset warning |
| Cyan | Fast blink | Connecting to WiFi |
| Green | Solid | Fan running |
| Blue | Solid | Timer active |
| Blue | Slow breathing | Timer + Interval combined |
| Purple | Solid | Interval mode active |
| Orange | Pulsing | AP mode (WiFi config) |
| Purple | Fast blink | OTA update in progress |

## Install as an App

The web interface can be added to your phone's home screen and then opens like an app, without browser bars. No MQTT or cloud account is needed; the app talks directly to the diffuser on your home network.

- **iPhone / iPad (Safari):** open the diffuser's address, tap Share → **Add to Home Screen**.
- **Android (Chrome):** menu → **Add to Home screen**. Chrome only offers a full "Install app" for HTTPS sites; over plain HTTP you get a home screen shortcut. For a full install on your own phone, open `chrome://flags/#unsafely-treat-insecure-origin-as-secure`, add the diffuser's address (e.g. `http://192.168.1.50`) and enable it.

Tip: give the diffuser a fixed IP address in your router and use that address for the home screen icon.

## Configuration

### Default Passwords

| Function | Default Password | Changeable |
|----------|------------------|------------|
| WiFi AP | `diffuser123` | Yes |
| OTA Updates (ESP32 / ESP32-C3) | `diffuser-ota` | Yes |

Change passwords in the web interface under Settings → Passwords. 8 to 31 characters. Restart required after change.

### Night Mode

Automatically dims the LED during specified hours:
- Configure start/end hour (0-23)
- Set dimmed brightness (0-100%, 0% turns the LED off at night)
- Enable/disable via web interface

Outside night hours the LED runs at full brightness.

## Troubleshooting

### Device won't connect to WiFi
1. Long press front button (3s) to enter AP mode
2. Connect to `Rituals-Diffuser-XXXX`
3. Reconfigure WiFi settings

### Device not appearing in Home Assistant
1. Verify MQTT broker settings
2. Check MQTT broker is reachable
3. Power cycle the device
4. Wait 30 seconds for discovery

### OTA upload fails
1. Ensure device is on same network
2. Try using IP address instead of hostname
3. PlatformIO or espota.py: check that port 3232 is not blocked. These work on ESP32 and ESP32-C3 only; on the ESP8266, use the web interface
4. Fallback: flash via serial connection

### Fan not spinning
The web interface shows **Fan not turning** (and Home Assistant's `Fan Problem` sensor turns on) when the fan gets power but the tachometer measures no rotation.
1. Check wiring connections (PWM and tachometer wires, fan connector)
2. Open Settings → Hardware diagnostics in the web interface
3. Press "Test" to verify the fan works
4. Doesn't turn, or only jerks now and then, at low speeds: press "Calibrate". It finds the lowest PWM at which the fan keeps turning and takes up to 2 minutes. Calibrated before v2.0.3? Run it again, older versions found a value that was too low

<p align="center">
  <img src="docs/images/hardware-diagnostics.png" alt="Hardware Diagnostics" width="250"/>
</p>

### Weak or dropping WiFi (ESP32-C3 in a metal housing)
The Genie housing is metal and shields WiFi strongly. The ESP32-C3 SuperMini's small antenna can lose 20 dB or more once the cover is on.
- Check the signal under Settings → WiFi (dBm). Better than -70 dBm is fine; around -80 dBm and weaker is unreliable.
- Use a board with an external antenna connector and place the antenna outside the metal, or where the original ESP8266 antenna was.
- With several access points (mesh), the diffuser joins the strongest one and switches when the signal drops below -67 dBm.

### Can't access 192.168.4.1 (AP mode)

**First, verify you're in AP mode:**
- LED should be **orange pulsing**
- WiFi network `Rituals-Diffuser-XXXX` should be visible
- Password: `diffuser123`

**If AP mode won't start:**
1. AP mode only activates when:
   - No WiFi credentials saved, OR
   - WiFi connection fails 3x (takes ~90 seconds), OR
   - Long press front button (3 seconds)
2. Check serial log for `[WIFI] AP started` and `[WIFI] AP IP: 192.168.4.1`
3. If `[WIFI] ERROR: Failed to start AP!` appears, wait: it is retried every minute (v2.0.3+). If it keeps failing, try factory reset (hold rear button 5 seconds)

**If connected but page won't load:**
1. Use `http://192.168.4.1/` (not https!)
2. Check your phone's WiFi details - Gateway should show `192.168.4.1`
3. Disable mobile data temporarily
4. Try a different browser or device

**If you see "Web interface files are missing or damaged":**
- The web interface files (filesystem) are missing, for example after an interrupted update
- Download `littlefs_esp8266.bin` (ESP8266), `spiffs_esp32.bin` (ESP32) or `spiffs_esp32c3.bin` (ESP32-C3) from the [latest release](https://github.com/martijnrenkema/Rituals-diffuser/releases)
- Upload it on the recovery page itself (ESP32), via Safe Update mode (ESP8266), or with esptool:
  ```bash
  # ESP8266: filesystem offset is 0x1E0000
  esptool.py write_flash 0x1E0000 littlefs_esp8266.bin
  ```

**Serial debug commands:**
```bash
# Monitor serial output (115200 baud)
pio device monitor -b 115200

# Or with screen
screen /dev/ttyUSB0 115200
```

Look for these log messages:
- `[WIFI] AP started: Rituals-Diffuser-XXXX` - AP is running
- `[WIFI] AP Password: diffuser123` - Password being used
- `[WIFI] AP IP: 192.168.4.1` - IP address assigned
- `[WEB] Server started on port 80` - Web server ready
- `[WIFI] DNS server started for captive portal` - Captive portal active

## Project Structure

```
├── src/
│   ├── main.cpp              # Main entry point
│   ├── config.h              # Pin definitions & settings
│   ├── fan_controller.*      # Fan control, timer, interval
│   ├── led_controller.*      # WS2812 RGB LED
│   ├── button_handler.*      # Button input handling
│   ├── storage.*             # Settings persistence
│   ├── filesystem.*          # Filesystem mount, recovery after failed updates
│   ├── wifi_manager.*        # WiFi connection, roaming
│   ├── web_server.*          # Web interface + OTA
│   ├── mqtt_handler.*        # MQTT + HA discovery
│   ├── rfid_handler.*        # NFC cartridge reader, usage accounting
│   ├── update_checker.*      # GitHub release check / auto-update (ESP32)
│   ├── sync_ota.*            # ESP8266 Safe Update mode
│   ├── state_lock.*          # Mutex between web handlers and main loop (ESP32)
│   └── ota_handler.*         # ArduinoOTA (ESP32)
├── data_src/                 # Web interface sources
├── data/                     # Gzipped web files (LittleFS on ESP8266, SPIFFS on ESP32)
│   ├── index.html.gz
│   ├── style.css.gz
│   ├── script.js.gz
│   ├── manifest.json.gz      # Home screen app manifest
│   ├── icon-192.png          # App icon
│   └── update.html.gz        # Redirect to the Firmware page (old links)
├── platformio.ini
└── README.md
```

## Building from Source

### Prerequisites
- [PlatformIO](https://platformio.org/) (VS Code extension or CLI)
- USB-to-Serial adapter

### Build Commands

```bash
# Build firmware
pio run -e esp32dev           # ESP32
pio run -e esp32c3_supermini  # ESP32-C3 SuperMini
pio run -e esp8266            # ESP8266

# Build filesystem
pio run -e esp32dev -t buildfs
pio run -e esp32c3_supermini -t buildfs
pio run -e esp8266 -t buildfs

# Upload firmware
pio run -e esp32dev -t upload
pio run -e esp32c3_supermini -t upload
pio run -e esp8266 -t upload

# Upload filesystem
pio run -e esp32dev -t uploadfs
pio run -e esp32c3_supermini -t uploadfs
pio run -e esp8266 -t uploadfs
```

## Dependencies

- [PubSubClient](https://github.com/knolleary/pubsubclient) - MQTT client
- [ArduinoJson](https://github.com/bblanchon/ArduinoJson) - JSON parsing
- [ESPAsyncWebServer](https://github.com/me-no-dev/ESPAsyncWebServer) - Async web server
- [FastLED](https://github.com/FastLED/FastLED) - WS2812 LED control (ESP32)
- [NeoPixelBus](https://github.com/Makuna/NeoPixelBus) - WS2812 LED control (ESP8266)
- [MFRC522](https://github.com/miguelbalboa/rfid) - RC522 / PN512 NFC reader (PN512 register settings from [MFRC522_PN512](https://github.com/nfc-rfid-reader-sdk/MFRC522_PN512))

Exact versions are pinned in `platformio.ini` so builds are reproducible.

## Credits

- Based on research from the [Home Assistant Community](https://community.home-assistant.io/t/replace-the-software-of-the-rituals-genie-esp-with-esphome/762356)
- Inspired by [Echnics/Perfume-Genie-ESPhome](https://github.com/Echnics/Perfume-Genie-ESPhome)
- Thanks to [@FredericMa](https://github.com/FredericMa) for ESP8266 optimization contributions ([PR #9](https://github.com/martijnrenkema/Rituals-diffuser/pull/9))
- Thanks to [@SgtBlade](https://github.com/SgtBlade) for finding the PN512 reader variant and the settings it needs ([#10](https://github.com/martijnrenkema/Rituals-diffuser/issues/10))

## License

MIT License - feel free to use and modify.

## Disclaimer

This project is not affiliated with Rituals Cosmetics. Use at your own risk. Modifying your device may void warranty.

## Changelog

### v2.0.3
**Fan:**
- Calibration found a minimum PWM that was much too low (5 instead of 30 on the test device): below its real minimum the fan jerks now and then, and one jerk counted as turning. It now needs 5 seconds of uninterrupted rotation, and waits until a running fan stands still before it starts. Worth running again if the fan doesn't turn at low speeds
- Turning the fan off during a calibration stops the calibration. It was ignored, so an update could start with the fan running
- Changing the minimum PWM or the PWM inversion no longer starts the fan during an interval pause
- Turning the fan on after moving the slider to 0 uses the last saved speed instead of always 50%
- Interval times above 255 seconds are limited to the maximum instead of wrapping around (300 became 44)
- Runtime no longer loses part of a minute at every save, or up to 30 minutes (ESP8266: up to 6 hours) at a restart

**Connection:**
- ESP32: an MQTT broker that can't be reached held up buttons, timer and LED for much longer than the intended 3 seconds per attempt
- ESP32: WiFi power saving was switched on again after AP mode; possible crash when WiFi dropped during a roaming scan
- The access point is retried when it fails to start
- AP mode: the connectivity checks of phones and laptops are redirected to the setup page. They were answered with "internet works", so the page didn't open by itself
- A new device name is sent to Home Assistant right away, without a restart

**Other:**
- Factory reset also erases the WiFi credentials that the WiFi driver stores itself
- Rear button: a factory reset can no longer follow without the red warning blink when the diffuser was busy for a moment
- The LED blinks during ArduinoOTA, GitHub and Safe Update updates; settings, runtime and logs are saved before every restart
- The usage of a cartridge no longer falls back when the same cartridge is detected again before its count was written to the tag
- OTA and AP passwords longer than 31 characters are refused; they were cut off without a message and then didn't work
- `POST /api/night`: a parameter that is left out keeps its stored value
- Web interface: a command that gets no answer reports an error after 10 seconds
- ESP32: status requests no longer read data while the main loop is changing it; the log page needs far less memory copying

### v2.0.2
**Web interface:**
- The interval switch and the interval times no longer jump back to their old value for a few seconds after changing them
- The cartridge card follows the cartridge: usage keeps counting on screen, and taking a cartridge out or putting another one in updates the text without reloading the page (it could keep showing "Removed" or the previous cartridge's usage)
- A banner shows when the diffuser can't be reached, and the page catches up by itself when it is back (after a restart, an update or a WiFi drop). If the first load failed, it is retried instead of leaving the page empty
- Changing the MQTT broker no longer erases the saved username and password: the username is filled in, and an empty password field keeps the saved password
- After saving WiFi settings, the page explains how to find the diffuser again
- A failed update download is shown on the Firmware page instead of silently returning to "update available"
- The speed slider no longer moves under your finger when a status update arrives while dragging

**Firmware:**
- ESP32/ESP32-C3: a firmware or web interface upload from the Firmware page could be aborted the moment it started ("Upload rejected"), after which every further upload was refused until a restart. Seen on the ESP32-C3
- Update check: a failed automatic check stopped all further automatic checks until a restart or a manual check. It is now retried every hour (ESP8266: until one check succeeded)
- The device name from Settings is now used for the device in Home Assistant (it was always "Rituals Diffuser"); the firmware version is shown on the device page
- ESP32 update from GitHub: the fan is turned off during the download, like the other update methods
- A cartridge that could not be read when it was inserted is read again on the next scans, instead of staying "Read Error" / "Unknown cartridge" until it is taken out and put back
- Timer countdown rounds up, so the last minute shows "1 min" instead of "0 min"
- Speeds above 100 sent over MQTT are limited to 100 instead of wrapping around
- `/api/fan` also returns the interval settings; `/api/status/lite` returns `rfid.has_tag`, `usage_minutes` and `first_use`; `/api/status` returns `mqtt.user` and `mqtt.has_password` (never the password itself)
- `POST /api/mqtt`: leaving out `user` or `password` keeps the stored value; an empty value clears it

### v2.0.1
**PN512 NFC reader support:**
- Some Genies have an NXP PN512 instead of an RC522 NFC reader. The firmware now detects the chip at boot (version register `0x82`) and applies the PN512 antenna and receiver settings, so cartridges are read on both. One firmware for both chips; OTA updates keep working
- Detected chip shown as `rfid.chip` in `/api/status`
- Reading, cartridge removal/reinsertion and saving usage on the cartridge confirmed on two PN512 Genies

### v2.0.0
**New look, installable as an app:**
- Web interface restyled after the Rituals app: warm blurred background that slowly breathes while the diffuser runs, translucent glass cards, serif typography, cream buttons and sand-coloured switches. Dark only
- Two tabs, Control and Settings; the firmware page moved under Settings
- Large on/off button, soft/intense speed slider, clear "Fan not turning" warning, dates like "30 Sep 2026"
- Smaller type on phones
- Installable on the home screen (web app manifest, app icon, full-screen on iPhone); see [Install as an App](#install-as-an-app)
- Still costs no RAM: all web files are served from flash (27 KB gzipped, including the icon)

**Scent detection:**
- Scent table corrected against the published code list: Happy Buddha, Oriental Vetiver, Black Oudh, Cotton Blossom, Precious Amber, Sweet Jasmine, Imperial Rose, Green Cardamom, Royal Tea and Jing Night were not recognized before
- Codes are matched at the start of page 4 instead of anywhere in the data, so a code can no longer match at a shifted position
- Cartridge usage in the original Rituals firmware's format (page 6: minutes at full speed, page 7: first-use date) is shown in the web interface and returned by `/api/status` as `usage_minutes` / `first_use`. The minutes are read from the tag and keep counting while the fan runs (100% speed counts fully, lower speeds proportionally less)
- Optional: **Settings → Cartridge → Save usage on cartridge** writes these two values back to the tag, like the original firmware, so the usage moves with the cartridge (off by default). Like the original, it writes when a blow period ends (fan off or interval pause), and at most every 10 minutes while the fan blows continuously, to limit tag wear. Only pages 6 and 7 are written, each write is verified, and only on NTAG21x tags where those pages are not locked or password protected; `/api/status` reports `rfid.write_usage` and `rfid.tag_writable`
- Home Assistant: new `Cartridge Usage` sensor; `Cartridge Present` now uses the plug device class, so it shows plugged in / unplugged instead of home / away
- ESP32: `/api/status` also returns `legacy_code` (page 4 in the original firmware's code format, for comparison with published lists), and `GET /api/rfid/pages` returns a read-only hex dump of tag pages 0-44

**WiFi:**
- ESP32: with several access points sharing one SSID (mesh, repeaters), the diffuser now joins the strongest one instead of the first one found on the lowest channel (the ESP8266 already did this)
- Roaming (ESP32 and ESP8266): while the signal is weaker than -67 dBm, the diffuser scans every 3 minutes and switches to an access point of the same network that is at least 10 dB stronger
- ESP32: `/api/status` returns the connected access point (`wifi.bssid`) and `wifi.channel`
- The diffuser registers as `rituals-diffuser` with the router (DHCP hostname), instead of a generic chip name

**Fan:**
- Auto-off failsafe: without a timer, the fan turns off after 4 hours without any interaction (web, Home Assistant/MQTT or button), so a forgotten diffuser doesn't empty a cartridge. Adjustable from 1 to 4 hours in the Timer card; every interaction restarts the period. The `∞` timer chip is now `Auto`, and Home Assistant's `Time Left` shows the auto-off countdown when no timer is set
- Stall detection: when the fan should run but the tachometer shows less than 200 RPM for 5 seconds (after 3 seconds of spin-up), the web interface shows "Fan not turning", the LED shows the error state, an error is logged and Home Assistant gets a `Fan Problem` binary sensor
- RPM is calculated over the time that actually passed, so a delayed loop no longer inflates the reading

**Settings:**
- Settings format v7 (for the new cartridge and auto-off settings). Existing settings, including WiFi and MQTT, are migrated automatically

**Filesystem robustness:**
- A failed or interrupted filesystem update (web upload, ArduinoOTA or GitHub update) no longer leaves a half-written partition: it is erased, and a power loss during the update is detected and cleaned up at the next boot. An empty or damaged filesystem never blocks startup
- When the web interface files are missing, the device shows a recovery page with a filesystem upload (ESP8266: a button to start Safe Update mode), in normal WiFi mode as well as in AP mode
- A failed ArduinoOTA upload now ends the OTA state (LED, MQTT and log saving resume) instead of waiting for a reboot
- Logs are saved via a temporary file, so a power loss during a save no longer corrupts the log file

### v1.11.0
**New web interface:**
- Redesigned UI with Control, Settings and Firmware tabs; bottom tab bar on phones, sidebar on desktop
- Follows the system light/dark mode, uses Inter (or the system font), one blue accent colour
- Settings are a grouped list showing the current state (WiFi network, MQTT broker, night mode hours, firmware version); tap a row to edit it
- Firmware updates (check, one-click install on ESP32, manual upload) moved from `update.html` into the Firmware tab; `update.html` redirects there
- Interval times save automatically; notifications replace pop-up alerts
- Smaller than before: 14.4 KB gzipped for all web files (was 15.5 KB)
- ESP8266 Safe Update page restyled to match

**Firmware:**
- New `POST /api/restart` endpoint (used by "Restart device" in Settings)
- ESP32-C3 reports its platform as `ESP32-C3`

For older versions, see [GitHub Releases](https://github.com/martijnrenkema/Rituals-diffuser/releases).
