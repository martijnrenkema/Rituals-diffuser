#ifndef CONFIG_H
#define CONFIG_H

// ===========================================
// Platform Detection
// ===========================================
#ifdef ESP8266
    #define PLATFORM_ESP8266
    #define PLATFORM_NAME "ESP8266"
#else
    #define PLATFORM_ESP32
    #ifdef ESP32C3_SUPERMINI
        #define PLATFORM_NAME "ESP32-C3"
    #else
        #define PLATFORM_NAME "ESP32"
    #endif
#endif

// ===========================================
// Feature Flags (override via build_flags)
// ESP8266_LITE=1 disables NFC + scent lookup to free RAM on ESP8266.
// ENABLE_NFC=0 disables the RC522 RFID reader entirely.
// ENABLE_SCENT=0 keeps cartridge detection but drops the scent name table.
// ===========================================
#if defined(ESP8266_LITE) && ESP8266_LITE
    #ifndef ENABLE_NFC
        #define ENABLE_NFC 0
    #endif
    #ifndef ENABLE_SCENT
        #define ENABLE_SCENT 0
    #endif
#endif
#ifndef ENABLE_NFC
    #define ENABLE_NFC 1
#endif
#ifndef ENABLE_SCENT
    #define ENABLE_SCENT 1
#endif

// ===========================================
// Pin Definitions - Rituals Perfume Genie 2.0
// ===========================================
#ifdef PLATFORM_ESP8266
    // Rituals Genie ESP-WROOM-02 pinout (verified via ESPHome project)
    #define FAN_PWM_PIN         4       // GPIO4 - Fan PWM speed control (blue wire)
    #define FAN_TACHO_PIN       5       // GPIO5 - Fan tachometer/RPM (yellow wire, TP17)
    #define LED_DATA_PIN        15      // GPIO15 - WS2812 RGB LED
    #define BUTTON_FRONT_PIN    16      // GPIO16 - Connect button (SW2) - was incorrectly 14
    #define BUTTON_REAR_PIN     3       // GPIO3 - Fan toggle button (SW1) - was incorrectly 13
    #define NUM_LEDS            1       // Single WS2812 LED

    // RC522 RFID Reader - Native on Rituals Genie board (HSPI)
    // Verified: ESP32-C3 SuperMini uses same PCB traces and works correctly
    // Standard ESP8266 HSPI pinout is correct
    #if ENABLE_NFC
        #define RC522_ENABLED   1
    #endif
    #define RC522_SCK_PIN       14      // GPIO14 - HSPI_CLK (standard)
    #define RC522_MOSI_PIN      13      // GPIO13 - HSPI_MOSI (standard)
    #define RC522_MISO_PIN      12      // GPIO12 - HSPI_MISO (standard)
    #define RC522_CS_PIN        0       // GPIO0 - Chip Select (boot pin, safe after boot)
    #define RC522_RST_PIN       2       // GPIO2 - Reset
#elif defined(ESP32C3_SUPERMINI)
    // ESP32-C3 SuperMini - soldered to original Rituals Genie ESP8266 pads
    // Wiring: ESP32-C3 GPIO → Original ESP8266 GPIO pad (uses existing PCB traces)
    // See DEVELOPMENT.md for the full wiring mapping
    #define FAN_PWM_PIN         3       // GPIO3 → ESP8266 GPIO4 pad (fan PWM, blue wire)
    #define FAN_TACHO_PIN       4       // GPIO4 → ESP8266 GPIO5 pad (fan tachometer)
    #define LED_DATA_PIN        10      // GPIO10 → ESP8266 GPIO15 pad (WS2812 LED)
    #define BUTTON_FRONT_PIN    0       // GPIO0 → ESP8266 GPIO16 pad (front button)
    #define BUTTON_REAR_PIN     1       // GPIO1 - NOT CONNECTED (ESP8266 GPIO3 pad unused)
    #define NUM_LEDS            1       // Single WS2812 LED

    // RC522 RFID Reader - using original Rituals board HSPI traces
    #if ENABLE_NFC
        #define RC522_ENABLED   1
    #endif
    #define RC522_SCK_PIN       6       // GPIO6 → ESP8266 GPIO14 pad (HSPI_CLK)
    #define RC522_MOSI_PIN      7       // GPIO7 → ESP8266 GPIO13 pad (HSPI_MOSI)
    #define RC522_MISO_PIN      20      // GPIO20 → ESP8266 GPIO12 pad (HSPI_MISO)
    #define RC522_CS_PIN        5       // GPIO5 → ESP8266 GPIO0 pad (Chip Select)
    #define RC522_RST_PIN       21      // GPIO21 → ESP8266 GPIO2 pad (Reset)
#else
    // ESP32 DevKit pinout voor Rituals Genie
    // Sluit de Genie board draden aan op deze ESP32 pinnen:
    #define FAN_PWM_PIN         25      // GPIO25 → Genie IO4 (fan PWM, blue wire)
    #define FAN_TACHO_PIN       26      // GPIO26 → Genie IO5/TP17 (tachometer, yellow wire)
    #define LED_DATA_PIN        27      // GPIO27 → Genie IO15 (WS2812 LED data)
    #define BUTTON_FRONT_PIN    13      // GPIO13 → Genie IO16 (Connect button SW2)
    #define BUTTON_REAR_PIN     14      // GPIO14 → Genie IO14 (Cold reset SW1)
    #define NUM_LEDS            1       // Single WS2812 LED

    // RC522 RFID Reader - VSPI on ESP32 DevKit
    #if ENABLE_NFC
        #define RC522_ENABLED   1
    #endif
    #define RC522_SCK_PIN       18      // GPIO18 - VSPI_CLK
    #define RC522_MOSI_PIN      23      // GPIO23 - VSPI_MOSI
    #define RC522_MISO_PIN      19      // GPIO19 - VSPI_MISO
    #define RC522_CS_PIN        16      // GPIO16 - Chip Select
    #define RC522_RST_PIN       17      // GPIO17 - Reset
#endif

// ===========================================
// PWM Configuration
// ===========================================
#ifdef PLATFORM_ESP8266
    #define PWM_FREQUENCY       25000   // 25kHz - above audible range (was 1kHz = audible whine)
    #define PWM_RANGE           255     // 8-bit PWM
#else
    #define PWM_FREQUENCY       25000   // 25kHz - optimal for 4-wire fans
    #define PWM_CHANNEL         0       // LEDC channel for fan PWM
    #define PWM_RESOLUTION      8       // 8-bit (0-255)
#endif

// ===========================================
// Fan Settings
// ===========================================
#define FAN_MIN_SPEED       0       // Minimum speed (0%)
#define FAN_MAX_SPEED       100     // Maximum speed (100%)
#define FAN_SOFT_START_MS   500     // Soft start duration

// Auto-off failsafe: without a timer the fan switches off after this many
// hours without any interaction (web, MQTT, button), so a forgotten diffuser
// doesn't empty a cartridge. Configurable 1..4 hours.
#define AUTO_OFF_DEFAULT_HOURS  4
#define AUTO_OFF_MAX_HOURS      4
#ifndef AUTO_OFF_UNIT_MS
#define AUTO_OFF_UNIT_MS        3600000UL   // One "hour" (overridable for tests)
#endif

// Stall detection: the fan output is on but the tachometer shows (almost) no
// rotation. Checked once per RPM sample after a spin-up grace period.
#define FAN_STALL_RPM       200     // Below this the fan counts as not turning
#define FAN_STALL_GRACE_MS  3000    // Spin-up time after the output switches on
#define FAN_STALL_SAMPLES   5       // Consecutive low samples (1 s each) before reporting
#define FAN_CALIBRATION_STEADY_MS 5000   // Rotation must last this long to count (jerks: up to ~3 s)
#define FAN_CALIBRATION_TIMEOUT_MS 120000 // Abort a calibration that never finishes
#define FAN_SPIN_DOWN_MAX_MS 10000   // Calibration: longest wait for a running fan to stop
#define FAN_SPEED_SAVE_DELAY_MS 5000 // Persist speed only after it stopped changing (flash wear)

// ===========================================
// Button Configuration
// ===========================================
#define BUTTON_DEBOUNCE_MS      50      // Debounce time
#define BUTTON_LONG_PRESS_MS    3000    // Front button long press: start AP mode
#define BUTTON_RESET_WARN_MS    1000    // Rear button: LED starts blinking red (release = cancel)
#define BUTTON_RESET_PRESS_MS   5000    // Rear button: factory reset

// ===========================================
// Timer Presets (minutes)
// ===========================================
#define TIMER_PRESET_1      30
#define TIMER_PRESET_2      60
#define TIMER_PRESET_3      90
#define TIMER_PRESET_4      120

// ===========================================
// Interval Mode Defaults
// ===========================================
#define INTERVAL_ON_DEFAULT     30  // seconds
#define INTERVAL_OFF_DEFAULT    30  // seconds
#define INTERVAL_MIN            10  // minimum seconds
#define INTERVAL_MAX            120 // maximum seconds

// ===========================================
// WiFi Settings
// ===========================================
#define WIFI_AP_SSID_PREFIX     "Rituals-Diffuser-"
#define WIFI_AP_PASSWORD        "diffuser123"
#define WIFI_CONNECT_TIMEOUT    30000           // 30 seconds
#define WIFI_RECONNECT_INTERVAL 60000           // 1 minute

// Roaming between access points sharing the same SSID.
// While the signal is weaker than the threshold, scan periodically and
// switch to another AP of the same network if it is clearly stronger.
#define WIFI_ROAM_RSSI_THRESHOLD  -67           // dBm
#define WIFI_ROAM_MIN_GAIN        10            // dB better than the current AP
#define WIFI_ROAM_CHECK_INTERVAL  180000        // 3 minutes
#define WIFI_ROAM_SETTLE_TIME     60000         // no roam check within 1 min after connecting

// ===========================================
// MQTT Settings
// ===========================================
#define MQTT_TOPIC_PREFIX       "rituals_diffuser"
#define MQTT_DISCOVERY_PREFIX   "homeassistant"
#define MQTT_RECONNECT_INTERVAL 5000            // 5 seconds
#define MQTT_KEEPALIVE          60              // seconds

// ===========================================
// Webserver Settings
// ===========================================
#define WEBSERVER_PORT          80

// ===========================================
// OTA Settings
// ===========================================
#define OTA_HOSTNAME            "rituals-diffuser"
#define OTA_PASSWORD            "diffuser-ota"  // Default, changeable in web UI -> Security
#define SYNC_OTA_TIMEOUT_MS     600000          // ESP8266 safe update mode: restart after 10 min idle
#define WEB_UPLOAD_TIMEOUT_MS   30000           // Abort a web OTA upload that stalls this long

// ===========================================
// NVS Storage Keys (EEPROM on ESP8266)
// ===========================================
#define NVS_NAMESPACE           "diffuser"
#define NVS_WIFI_SSID           "wifi_ssid"
#define NVS_WIFI_PASS           "wifi_pass"
#define NVS_MQTT_HOST           "mqtt_host"
#define NVS_MQTT_PORT           "mqtt_port"
#define NVS_MQTT_USER           "mqtt_user"
#define NVS_MQTT_PASS           "mqtt_pass"
#define NVS_DEVICE_NAME         "device_name"
#define NVS_FAN_SPEED           "fan_speed"
#define NVS_FAN_MIN_PWM         "fan_min_pwm"
#define NVS_INTERVAL_ON         "interval_on"
#define NVS_INTERVAL_OFF        "interval_off"
#define NVS_INTERVAL_ENABLED    "interval_en"
#define NVS_TOTAL_RUNTIME       "total_run"
#define NVS_OTA_PASSWORD        "ota_pass"
#define NVS_AP_PASSWORD         "ap_pass"
#define NVS_NIGHT_ENABLED       "night_en"
#define NVS_NIGHT_START         "night_start"
#define NVS_NIGHT_END           "night_end"
#define NVS_NIGHT_BRIGHT        "night_bri"
#define NVS_RFID_WRITE          "rfid_write"
#define NVS_AUTO_OFF            "auto_off"

// ===========================================
// LED Colors (RGB)
// ===========================================
#define LED_COLOR_OFF           0x000000
#define LED_COLOR_RED           0xFF0000    // Disconnected / Error
#define LED_COLOR_GREEN         0x00FF00    // Fan running
#define LED_COLOR_BLUE          0x0000FF    // Connected, idle
#define LED_COLOR_PURPLE        0xFF00FF    // OTA update
#define LED_COLOR_ORANGE        0xFF8000    // AP mode
#define LED_COLOR_CYAN          0x00FFFF    // WiFi connecting
#define LED_COLOR_WHITE         0xFFFFFF    // Full brightness

// ===========================================
// LED Blink Patterns (ms)
// ===========================================
#define LED_BLINK_FAST          100     // WiFi connecting
#define LED_BLINK_SLOW          500     // AP mode / factory reset warning
#define LED_DEFAULT_BRIGHTNESS  100     // Daytime brightness (%) - night mode dims below this
#define NIGHT_MODE_CHECK_INTERVAL_MS 5000 // How often the day/night state is evaluated

// ===========================================
// Misc
// ===========================================
#define SERIAL_BAUD             115200
#define TACHO_PULSES_PER_REV    2       // Most fans have 2 pulses per revolution

// ===========================================
// Firmware Version (centralized)
// ===========================================
#define FIRMWARE_VERSION        "2.0.3"

// ===========================================
// Update Checker Settings
// ===========================================
#define UPDATE_CHECK_INTERVAL   86400000UL  // 24 hours in milliseconds
#define UPDATE_GITHUB_REPO      "martijnrenkema/Rituals-diffuser"
#define UPDATE_CHECK_TIMEOUT    15000       // 15 seconds HTTP timeout

#endif // CONFIG_H
