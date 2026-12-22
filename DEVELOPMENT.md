# Development Guide

How to build, change, test and release this firmware. For wiring, first installation and daily use, see the [README](README.md).

## Setup

You need Python 3, Git and [PlatformIO](https://platformio.org/) (the command line tool, or the VS Code extension).

```bash
# Install PlatformIO in its own virtual environment
python3 -m venv ~/.platformio-venv
~/.platformio-venv/bin/pip install platformio
alias pio="$HOME/.platformio-venv/bin/pio"   # add this line to .bashrc or .zshrc to keep it

git clone https://github.com/martijnrenkema/Rituals-diffuser.git
cd Rituals-diffuser
```

PlatformIO downloads the toolchains and libraries during the first build. All versions are pinned in `platformio.ini`, so everyone builds with the same ones. Change a version deliberately and test again on a device.

## Build environments

| Environment | Hardware | Web files | LED library |
|-------------|----------|-----------|-------------|
| `esp8266` | Original Genie chip (ESP-WROOM-02, 2 MB flash) | LittleFS | NeoPixelBus |
| `esp32dev` | ESP32 DevKit | SPIFFS | FastLED |
| `esp32c3_supermini` | ESP32-C3 SuperMini | SPIFFS | FastLED |

Always choose an environment with `-e`. A plain `pio run` builds every environment in `platformio.ini`, and these are special:

- `esp32_ota` and `esp32c3_ota` are the same builds, uploaded over WiFi.
- `esp8266_ota` can't upload: ArduinoOTA is disabled in the ESP8266 firmware to save RAM. Use Safe Update mode, see [Upload over WiFi](#upload-over-wifi).
- `esp32c3_rfid_test` needs `src/rc522_test.cpp`, which is not in the repository, so it doesn't build from a fresh clone.

Optional flags to save RAM on the ESP8266, for `build_flags` in `platformio.ini`:

| Flag | Effect |
|------|--------|
| `-DENABLE_NFC=0` | No NFC reader |
| `-DENABLE_SCENT=0` | Keeps the NFC reader, leaves out the scent names |
| `-DESP8266_LITE=1` | Both of the above |

## Build, flash and monitor

```bash
pio run -e esp32c3_supermini                 # firmware
pio run -e esp32c3_supermini -t buildfs      # web files

pio run -e esp32c3_supermini -t upload --upload-port /dev/ttyACM0
pio run -e esp32c3_supermini -t uploadfs --upload-port /dev/ttyACM0

pio device monitor -b 115200
```

On macOS the port looks like `/dev/cu.usbmodem-XXXX` (ESP32-C3) or `/dev/cu.usbserial-XXXX`.

The output is in `.pio/build/<environment>/`: `firmware.bin`, and `littlefs.bin` (ESP8266) or `spiffs.bin` (ESP32, ESP32-C3).

The first flash of a new ESP32 board has to go through PlatformIO, because that also writes the bootloader and the partition table. Flash addresses and `esptool` commands are in the [README](README.md#step-2-flash-firmware).

### Serial flashing on the original Genie board

Make a [backup of the original firmware](README.md#step-1-backup-original-firmware-important) first. The serial connection on this board can be unstable, and these settings are the reliable ones:

1. Connect only TX, RX and GND of the USB-to-serial adapter. Leave its 3.3V unconnected: the Genie board has its own power.
2. Disconnect the power, connect GPIO0 to GND, and connect the power again.
3. Start flashing within a few seconds:
   ```bash
   esptool.py --port /dev/ttyUSB0 --chip esp8266 --baud 57600 --no-stub \
     write_flash --no-compress 0x0 .pio/build/esp8266/firmware.bin
   ```
4. Repeat step 2, then flash the web files:
   ```bash
   esptool.py --port /dev/ttyUSB0 --chip esp8266 --baud 57600 --no-stub \
     write_flash --no-compress 0x1E0000 .pio/build/esp8266/littlefs.bin
   ```
5. Disconnect GPIO0 from GND and power cycle the board.

### ESP32-C3 on the original Genie board

An ESP32-C3 SuperMini can be soldered to the pads of the removed ESP8266, so the existing traces are used:

| ESP32-C3 | ESP8266 pad | Function |
|----------|-------------|----------|
| GPIO0 | GPIO16 | Front button |
| GPIO3 | GPIO4 | Fan PWM |
| GPIO4 | GPIO5 | Fan tachometer |
| GPIO5 | GPIO0 | NFC chip select |
| GPIO6 | GPIO14 | NFC SCK |
| GPIO7 | GPIO13 | NFC MOSI |
| GPIO20 | GPIO12 | NFC MISO |
| GPIO21 | GPIO2 | NFC reset |
| GPIO10 | GPIO15 | LED data |

The firmware expects the rear button on GPIO1, but it has no pad in this setup. The pins of all platforms are defined in `src/config.h`.

## Upload over WiFi

Settings are kept with every method. New web files clear the system log, because it is stored on the same filesystem.

**ESP32 and ESP32-C3, with PlatformIO:**

```bash
pio run -e esp32c3_ota -t upload --upload-port <device-ip>
pio run -e esp32c3_ota -t uploadfs --upload-port <device-ip>
```

If you changed the OTA password in the web interface, change `--auth` in `platformio.ini` as well (and don't commit it).

**ESP32 and ESP32-C3, with curl:**

```bash
curl -H "Expect:" -F "file=@.pio/build/esp32c3_supermini/firmware.bin" http://<device-ip>/api/update/firmware
curl -H "Expect:" -F "file=@.pio/build/esp32c3_supermini/spiffs.bin" http://<device-ip>/api/update/filesystem
```

The device restarts after each file. Wait until it is back before you send the next one.

**ESP8266:** open **Settings → Firmware** in the web interface. It starts Safe Update mode: the normal web server and MQTT stop to free memory, and a small upload page takes over. The device restarts after an upload, or after 10 minutes without activity.

## How the firmware works

The [README](README.md#project-structure) lists what each source file does. These are the rules that aren't obvious from a single file.

### Main loop and web requests

`loop()` in `main.cpp` runs all components one after another. Nothing in it may block for long: use `millis()` instead of `delay()`, and compare times by subtraction (`now - start >= interval`), which keeps working when `millis()` overflows.

On the ESP32 and ESP32-C3, HTTP handlers run in a separate task (AsyncTCP), at the same time as the main loop. On the ESP8266 they don't, so a mistake here only shows up on an ESP32:

- Take the lock before you touch shared state: `LOCK_OR_503(request)` in an HTTP handler, `StateLock lock;` elsewhere. It does nothing on the ESP8266.
- Read `millis()` after taking the lock. A request that was handled while you waited may have stored a newer time, and the subtraction then wraps around.
- Do slow work (connecting, restarting, checking for updates) in the main loop. The handler sets a flag, and `WebServer::loop()` acts on it after the response has been sent. On the ESP8266, a handler that calls `delay()` or `yield()` crashes the device.
- Start every handler that changes something with `if (rejectCrossSite(request)) return;`, so other websites can't control the diffuser through a visitor's browser.
- Register specific routes before general ones. `/api/status` also matches `/api/status/lite`, and the first match wins.

### Updates and restarts

- `otaInProgress` is true during an update. Don't write to the filesystem while it is set.
- Call `saveBeforeRestart()` before a planned restart. It stores the fan speed, the runtime and the log, which are otherwise saved with a delay to limit flash wear. Don't call it after a factory reset.

### Memory on the ESP8266

RAM is the tightest limit on this chip. Keep constant text in flash (`PROGMEM`, `F()`), prefer fixed buffers over `String`, and stream large responses instead of building them in memory. The update check needs a large block of free RAM for HTTPS, so check the `[HEAP]` lines in the serial output after adding features.

### LED library

The ESP8266 drives the LED on GPIO15, a boot pin, where the timing of FastLED conflicts with WiFi. NeoPixelBus with the BitBang method solves that. The ESP32 and ESP32-C3 use FastLED without problems, so keep it that way.

## Adding a setting

The two platforms store settings differently, so a new setting needs both:

- **ESP32 and ESP32-C3:** each setting has its own key in NVS. Add an `NVS_...` name to `config.h` (15 characters at most), and read and write it in `storage.cpp` with a default value.
- **ESP8266:** the whole `DiffuserSettings` struct is written to the emulated EEPROM. Changing its size or order makes the saved settings of every user invalid. Take bytes from `reserved` instead, and treat 0 as "not set" in `ensureDefaults()`. If the layout really has to change, increase `SETTINGS_MAGIC` and add a migration in `Storage::load()`.

## Changing the web interface

Edit the files in `data_src/`. The device only gets the compressed copies in `data/`, so update those as well and commit both:

```bash
for f in index.html style.css script.js manifest.json update.html; do
  gzip -9 -n -c "data_src/$f" > "data/$f.gz"
done
cp data_src/icon-192.png data/
```

`-n` leaves the date out, so files that didn't change stay identical in Git.

## HTTP API

`POST` parameters are sent as form fields, and answers are JSON. There is no login. An ESP32 answers `503` when it is busy: try again.

```bash
curl -d "power=on" -d "speed=40" http://<device-ip>/api/fan
```

| Endpoint | Parameters or result |
|----------|----------------------|
| `GET /api/status` | Complete status |
| `GET /api/status/lite` | Short status, polled by the web interface |
| `POST /api/fan` | `power` (`on`, `off`), `speed` (0-100), `timer` (minutes, 0 = none), `auto_off` (1-4 hours), `interval` (`true`, `false`), `interval_on` and `interval_off` together (10-120 seconds) |
| `POST /api/wifi` | `ssid`, `password` (empty for an open network) |
| `POST /api/mqtt` | `host`, `port` (default 1883), `user`, `password`. Leaving out `user` or `password` keeps the stored value |
| `POST /api/device` | `name` (1-31 characters) |
| `GET`, `POST /api/night` | `enabled` (`true`, `false`), `start` and `end` (hour, 0-23), `brightness` (0-100) |
| `GET`, `POST /api/passwords` | `ota_password`, `ap_password` (8-31 characters). `GET` only tells whether they were changed |
| `POST /api/rfid/settings` | `write_usage` (`true`, `false`) |
| `GET /api/rfid/pages` | Raw pages of the cartridge tag (ESP32, ESP32-C3) |
| `GET`, `DELETE /api/logs` | Read or clear the system log |
| `GET /api/diagnostic` | Fan, LED and button state, pin numbers |
| `GET /api/diagnostic/buttons` | Button state |
| `POST /api/diagnostic/led` | `action`: `test`, `red`, `green`, `blue`, `off`, `reset` |
| `POST /api/diagnostic/fan` | `action`: `test`, `on`, `off`, `calibrate`, or with a `value`: `speed` (0-100), `rawpwm` (0-255), `setmin` (0-255), `invert` (`true`, `false`) |
| `GET /api/update/status` | Result of the last update check, download progress |
| `POST /api/update/check` | Check GitHub for a new release |
| `POST /api/update/install` | Install the new release (ESP32, ESP32-C3) |
| `POST /api/update/firmware`, `/api/update/filesystem` | Upload a `.bin` file (ESP32, ESP32-C3) |
| `POST /api/ota/prepare` | Start Safe Update mode (ESP8266) |
| `POST /api/restart` | Restart |
| `POST /api/reset` | Factory reset, without confirmation |

## MQTT

All topics start with `rituals_diffuser_<id>`, where `<id>` is the MAC address in lowercase without colons. The device publishes its state (retained) and the Home Assistant discovery messages under `homeassistant/`. The [README](README.md#entities-created) lists the entities.

| Command topic | Payload |
|---------------|---------|
| `.../fan/set` | `ON`, `OFF` |
| `.../fan/speed/set` | 0-100 |
| `.../fan/preset/set` | `30m`, `60m`, `90m`, `120m`, `Cont` |
| `.../interval/set` | `ON`, `OFF` |
| `.../interval_on/set`, `.../interval_off/set` | 10-120 (seconds) |

`.../availability` is `online` or `offline`.

A new entity needs a discovery step and a state step in `mqtt_handler.cpp`; messages are sent one per step, so the main loop keeps running. Keep discovery messages short: on the ESP8266 a complete MQTT packet has to fit in 768 bytes.

## Before you commit

- Write code, comments and documentation in English, and follow the existing style.
- Build all three platforms. They share most of the code, so a change for one can break another.
- Test on a device. Check at least that it reconnects to WiFi and MQTT, that the settings are still there, and that the system log shows no errors.
- Update the README when behaviour, entities or settings change.

## Releasing a new version

Devices find updates through GitHub Releases. Without a published release, nobody sees the new version.

1. **Version:** change `FIRMWARE_VERSION` in `src/config.h`. This is the only place in the code. Use `MAJOR.MINOR.PATCH`: patch for fixes, minor for new features, major for big changes.
2. **README:** update the version badge and the changelog. Keep the last few versions there; older ones are on the releases page.
3. **Build** everything from a clean state:
   ```bash
   pio run -e esp8266 -e esp32dev -e esp32c3_supermini -t clean
   pio run -e esp8266 -e esp32dev -e esp32c3_supermini
   pio run -e esp8266 -e esp32dev -e esp32c3_supermini -t buildfs
   ```
4. **Test** these builds on a device.
5. **Collect the files** under these exact names. The ESP32 and ESP32-C3 use them to find their download:
   ```bash
   V=2.1.0                       # the new version
   mkdir -p release-v$V
   cp .pio/build/esp8266/firmware.bin            release-v$V/firmware_esp8266.bin
   cp .pio/build/esp8266/littlefs.bin            release-v$V/littlefs_esp8266.bin
   cp .pio/build/esp32dev/firmware.bin           release-v$V/firmware_esp32.bin
   cp .pio/build/esp32dev/spiffs.bin             release-v$V/spiffs_esp32.bin
   cp .pio/build/esp32c3_supermini/firmware.bin  release-v$V/firmware_esp32c3.bin
   cp .pio/build/esp32c3_supermini/spiffs.bin    release-v$V/spiffs_esp32c3.bin
   ```
   Git ignores `.bin` files: they are only distributed through GitHub Releases.
6. **Release notes:** write `release-v$V/RELEASE_NOTES.md`, with the changes, how to update, and the table of files and flash addresses.
7. **Commit and push** to `main`.
8. **Publish** the release. The tag is `v` followed by exactly the version from `config.h`:
   ```bash
   gh release create v$V --title "v$V - Short title" \
     --notes-file release-v$V/RELEASE_NOTES.md release-v$V/*.bin
   ```
9. **Check** on a device that **Settings → Firmware** finds the new release.

Devices only look at the latest published release. Drafts and pre-releases are not offered as an update.
