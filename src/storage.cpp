#include "storage.h"
#include "config.h"

#ifdef PLATFORM_ESP8266
    #include <EEPROM.h>
    // The EEPROM library keeps a RAM copy of the whole emulated EEPROM while it
    // is open. Settings are cached in _settings anyway, so only open it for the
    // duration of a read or write (saves ~440 bytes heap permanently).
    #define EEPROM_SIZE (sizeof(DiffuserSettings) + 16)  // Extra padding

    static void eepromWrite(const DiffuserSettings& settings) {
        EEPROM.begin(EEPROM_SIZE);
        EEPROM.put(0, settings);
        EEPROM.end();  // Commits (only if changed) and frees the buffer
    }
#else
    #include <Preferences.h>
    static Preferences prefs;
#endif

Storage storage;

void Storage::begin() {
#ifdef PLATFORM_ESP8266
    Serial.println("[STORAGE] EEPROM initialized");
#else
    prefs.begin(NVS_NAMESPACE, false);
    Serial.println("[STORAGE] NVS initialized");
#endif

    // Load settings on init
    _settings = load();
    _loaded = true;
}

DiffuserSettings Storage::load() {
    DiffuserSettings settings;
    memset(&settings, 0, sizeof(settings));

#ifdef PLATFORM_ESP8266
    EEPROM.begin(EEPROM_SIZE);
    EEPROM.get(0, settings);

    // v6 -> v7: identical layout; the old reserved fields may still hold
    // update checker data, so clear them instead of discarding all settings
    if (settings.magic == SETTINGS_MAGIC_V6) {
        settings.autoOffHours = 0;  // ensureDefaults() sets the default
        memset(settings.reserved, 0, sizeof(settings.reserved));
        settings.rfidWriteUsage = false;
        settings.magic = SETTINGS_MAGIC;
        EEPROM.put(0, settings);
        EEPROM.commit();
        Serial.println("[STORAGE] Settings migrated to v7");
    }

    // Check magic number
    if (settings.magic != SETTINGS_MAGIC) {
        Serial.println("[STORAGE] No valid settings found, initializing defaults");
        memset(&settings, 0, sizeof(settings));
        settings.magic = SETTINGS_MAGIC;
        ensureDefaults(settings);
        // Persist defaults to EEPROM so we don't reinitialize every boot
        EEPROM.put(0, settings);
        EEPROM.commit();
        Serial.println("[STORAGE] Defaults saved to EEPROM");
    }
    EEPROM.end();  // Free the RAM copy
#else
    // ESP32: Use Preferences
    String ssid = prefs.getString(NVS_WIFI_SSID, "");
    String pass = prefs.getString(NVS_WIFI_PASS, "");
    strlcpy(settings.wifiSsid, ssid.c_str(), sizeof(settings.wifiSsid));
    strlcpy(settings.wifiPassword, pass.c_str(), sizeof(settings.wifiPassword));

    String mqttHost = prefs.getString(NVS_MQTT_HOST, "");
    settings.mqttPort = prefs.getUShort(NVS_MQTT_PORT, 1883);
    String mqttUser = prefs.getString(NVS_MQTT_USER, "");
    String mqttPass = prefs.getString(NVS_MQTT_PASS, "");
    strlcpy(settings.mqttHost, mqttHost.c_str(), sizeof(settings.mqttHost));
    strlcpy(settings.mqttUser, mqttUser.c_str(), sizeof(settings.mqttUser));
    strlcpy(settings.mqttPassword, mqttPass.c_str(), sizeof(settings.mqttPassword));

    String deviceName = prefs.getString(NVS_DEVICE_NAME, "Rituals Diffuser");
    strlcpy(settings.deviceName, deviceName.c_str(), sizeof(settings.deviceName));

    settings.fanSpeed = prefs.getUChar(NVS_FAN_SPEED, 50);
    settings.intervalEnabled = prefs.getBool(NVS_INTERVAL_ENABLED, false);
    settings.intervalOnTime = prefs.getUChar(NVS_INTERVAL_ON, INTERVAL_ON_DEFAULT);
    settings.intervalOffTime = prefs.getUChar(NVS_INTERVAL_OFF, INTERVAL_OFF_DEFAULT);
    settings.totalRuntimeMinutes = prefs.getULong(NVS_TOTAL_RUNTIME, 0);

    // OTA/AP passwords
    String otaPass = prefs.getString(NVS_OTA_PASSWORD, "");
    String apPass = prefs.getString(NVS_AP_PASSWORD, "");
    strlcpy(settings.otaPassword, otaPass.c_str(), sizeof(settings.otaPassword));
    strlcpy(settings.apPassword, apPass.c_str(), sizeof(settings.apPassword));

    // Night mode
    settings.nightModeEnabled = prefs.getBool(NVS_NIGHT_ENABLED, false);
    settings.nightModeStart = prefs.getUChar(NVS_NIGHT_START, 22);
    settings.nightModeEnd = prefs.getUChar(NVS_NIGHT_END, 7);
    settings.nightModeBrightness = prefs.getUChar(NVS_NIGHT_BRIGHT, 10);
    settings.rfidWriteUsage = prefs.getBool(NVS_RFID_WRITE, false);
    settings.autoOffHours = prefs.getUChar(NVS_AUTO_OFF, AUTO_OFF_DEFAULT_HOURS);
#endif

    ensureDefaults(settings);
    Serial.println("[STORAGE] Settings loaded");
    return settings;
}

void Storage::save(const DiffuserSettings& settings) {
    _settings = settings;
    _settings.magic = SETTINGS_MAGIC;

#ifdef PLATFORM_ESP8266
    eepromWrite(_settings);
    _pendingRuntimeMinutes = 0;  // Part of the settings, so stored as well
#else
    prefs.putString(NVS_WIFI_SSID, settings.wifiSsid);
    prefs.putString(NVS_WIFI_PASS, settings.wifiPassword);
    prefs.putString(NVS_MQTT_HOST, settings.mqttHost);
    prefs.putUShort(NVS_MQTT_PORT, settings.mqttPort);
    prefs.putString(NVS_MQTT_USER, settings.mqttUser);
    prefs.putString(NVS_MQTT_PASS, settings.mqttPassword);
    prefs.putString(NVS_DEVICE_NAME, settings.deviceName);
    prefs.putUChar(NVS_FAN_SPEED, settings.fanSpeed);
    prefs.putBool(NVS_INTERVAL_ENABLED, settings.intervalEnabled);
    prefs.putUChar(NVS_INTERVAL_ON, settings.intervalOnTime);
    prefs.putUChar(NVS_INTERVAL_OFF, settings.intervalOffTime);
    // OTA/AP passwords
    prefs.putString(NVS_OTA_PASSWORD, settings.otaPassword);
    prefs.putString(NVS_AP_PASSWORD, settings.apPassword);
    // Night mode
    prefs.putBool(NVS_NIGHT_ENABLED, settings.nightModeEnabled);
    prefs.putUChar(NVS_NIGHT_START, settings.nightModeStart);
    prefs.putUChar(NVS_NIGHT_END, settings.nightModeEnd);
    prefs.putUChar(NVS_NIGHT_BRIGHT, settings.nightModeBrightness);
    prefs.putBool(NVS_RFID_WRITE, settings.rfidWriteUsage);
    prefs.putUChar(NVS_AUTO_OFF, settings.autoOffHours);
#endif

    Serial.println("[STORAGE] Settings saved");
}

void Storage::commit() {
    save(_settings);
}

void Storage::setWiFi(const char* ssid, const char* password) {
    strlcpy(_settings.wifiSsid, ssid, sizeof(_settings.wifiSsid));
    strlcpy(_settings.wifiPassword, password, sizeof(_settings.wifiPassword));
    commit();
    Serial.println("[STORAGE] WiFi credentials saved");
}

void Storage::setMQTT(const char* host, uint16_t port, const char* user, const char* password) {
    strlcpy(_settings.mqttHost, host, sizeof(_settings.mqttHost));
    _settings.mqttPort = port;
    strlcpy(_settings.mqttUser, user, sizeof(_settings.mqttUser));
    strlcpy(_settings.mqttPassword, password, sizeof(_settings.mqttPassword));
    commit();
    Serial.println("[STORAGE] MQTT config saved");
}

void Storage::setDeviceName(const char* name) {
    strlcpy(_settings.deviceName, name, sizeof(_settings.deviceName));
    commit();
    Serial.println("[STORAGE] Device name saved");
}

void Storage::setFanSpeed(uint8_t speed) {
    // Only save if value actually changed (reduces flash wear)
    if (_settings.fanSpeed != speed) {
        _settings.fanSpeed = speed;
        commit();
    }
}

void Storage::setFanMinPWM(uint8_t minPWM) {
    _settings.fanMinPWM = minPWM;
#ifdef PLATFORM_ESP8266
    commit();
#else
    // ESP32: Save directly to NVS to ensure persistence
    prefs.putUChar(NVS_FAN_MIN_PWM, minPWM);
#endif
    Serial.printf("[STORAGE] Fan minPWM saved: %d\n", minPWM);
}

uint8_t Storage::getFanMinPWM() {
#ifdef PLATFORM_ESP8266
    return _settings.fanMinPWM;
#else
    // ESP32: Read directly from NVS
    return prefs.getUChar(NVS_FAN_MIN_PWM, 0);
#endif
}

void Storage::setIntervalMode(bool enabled, uint8_t onTime, uint8_t offTime) {
    // Only save if values actually changed (reduces flash wear)
    if (_settings.intervalEnabled != enabled ||
        _settings.intervalOnTime != onTime ||
        _settings.intervalOffTime != offTime) {
        _settings.intervalEnabled = enabled;
        _settings.intervalOnTime = onTime;
        _settings.intervalOffTime = offTime;
        commit();
        Serial.println("[STORAGE] Interval settings saved");
    }
}

void Storage::setOTAPassword(const char* password) {
    strlcpy(_settings.otaPassword, password, sizeof(_settings.otaPassword));
    commit();
    Serial.println("[STORAGE] OTA password saved");
}

void Storage::setAPPassword(const char* password) {
    strlcpy(_settings.apPassword, password, sizeof(_settings.apPassword));
    commit();
    Serial.println("[STORAGE] AP password saved");
}

const char* Storage::getOTAPassword() {
    if (strlen(_settings.otaPassword) > 0) {
        return _settings.otaPassword;
    }
    // Documented default (README) - users can change it in the web UI
    return OTA_PASSWORD;
}

const char* Storage::getAPPassword() {
    // WiFi.softAP requires minimum 8 character password
    if (strlen(_settings.apPassword) >= 8) {
        return _settings.apPassword;
    }
    // Simple default password for easy setup
    return WIFI_AP_PASSWORD;
}

bool Storage::hasWiFiCredentials() {
    return strlen(_settings.wifiSsid) > 0;
}

bool Storage::hasMQTTConfig() {
    return strlen(_settings.mqttHost) > 0;
}

void Storage::reset() {
    memset(&_settings, 0, sizeof(_settings));
    _settings.magic = 0;  // Invalidate magic

#ifdef PLATFORM_ESP8266
    eepromWrite(_settings);
#else
    prefs.clear();
#endif

    Serial.println("[STORAGE] Factory reset complete");
}

void Storage::ensureDefaults(DiffuserSettings& settings) {
    if (settings.mqttPort == 0) settings.mqttPort = 1883;
    if (settings.fanSpeed == 0) settings.fanSpeed = 50;
    if (settings.autoOffHours == 0 || settings.autoOffHours > AUTO_OFF_MAX_HOURS) {
        settings.autoOffHours = AUTO_OFF_DEFAULT_HOURS;
    }
    if (settings.intervalOnTime < INTERVAL_MIN || settings.intervalOnTime > INTERVAL_MAX) {
        settings.intervalOnTime = INTERVAL_ON_DEFAULT;
    }
    if (settings.intervalOffTime < INTERVAL_MIN || settings.intervalOffTime > INTERVAL_MAX) {
        settings.intervalOffTime = INTERVAL_OFF_DEFAULT;
    }
    if (strlen(settings.deviceName) == 0) {
        strcpy(settings.deviceName, "Rituals Diffuser");
    }
    // Night mode defaults
    if (settings.nightModeStart == 0 && settings.nightModeEnd == 0) {
        settings.nightModeStart = 22;  // 10 PM
        settings.nightModeEnd = 7;     // 7 AM
        settings.nightModeBrightness = 10;  // 10% brightness
    }
}

// Usage Statistics
void Storage::addRuntimeMinutes(uint32_t minutes) {
    _settings.totalRuntimeMinutes += minutes;
    _pendingRuntimeMinutes += minutes;

#ifdef PLATFORM_ESP8266
    // ESP8266: Batch writes to reduce flash wear (~100K cycle limit)
    // Only commit to EEPROM every 6 hours or when flushRuntime() is called (fan off)
    if (_pendingRuntimeMinutes >= 360) {
        commit();
        _pendingRuntimeMinutes = 0;
        Serial.printf("[STORAGE] Runtime saved: %lu minutes\n", (unsigned long)_settings.totalRuntimeMinutes);
    }
#else
    // ESP32: NVS has wear leveling, safe to write more often
    prefs.putULong(NVS_TOTAL_RUNTIME, _settings.totalRuntimeMinutes);
    _pendingRuntimeMinutes = 0;
    Serial.printf("[STORAGE] Runtime saved: %lu minutes\n", (unsigned long)_settings.totalRuntimeMinutes);
#endif
}

void Storage::flushRuntime() {
    if (_pendingRuntimeMinutes == 0) return;
#ifdef PLATFORM_ESP8266
    commit();
#else
    prefs.putULong(NVS_TOTAL_RUNTIME, _settings.totalRuntimeMinutes);
#endif
    Serial.printf("[STORAGE] Runtime flushed: %lu minutes\n", (unsigned long)_settings.totalRuntimeMinutes);
    _pendingRuntimeMinutes = 0;
}

uint32_t Storage::getTotalRuntimeMinutes() {
    return _settings.totalRuntimeMinutes;
}

// Night Mode
void Storage::setNightMode(bool enabled, uint8_t startHour, uint8_t endHour, uint8_t brightness) {
    _settings.nightModeEnabled = enabled;
    _settings.nightModeStart = startHour;
    _settings.nightModeEnd = endHour;
    _settings.nightModeBrightness = brightness;
    commit();
    Serial.printf("[STORAGE] Night mode: %s (%02d:00-%02d:00, %d%% brightness)\n",
                  enabled ? "ON" : "OFF", startHour, endHour, brightness);
}

void Storage::setAutoOffHours(uint8_t hours) {
    _settings.autoOffHours = constrain(hours, 1, AUTO_OFF_MAX_HOURS);
    commit();
    Serial.printf("[STORAGE] Auto-off: %u h\n", _settings.autoOffHours);
}

void Storage::setRfidWriteUsage(bool enabled) {
    _settings.rfidWriteUsage = enabled;
    commit();
    Serial.printf("[STORAGE] Cartridge usage write-back: %s\n", enabled ? "ON" : "OFF");
}

bool Storage::isNightModeEnabled() {
    return _settings.nightModeEnabled;
}

bool Storage::isNightModeActive(uint8_t currentHour) {
    if (!_settings.nightModeEnabled) return false;

    uint8_t start = _settings.nightModeStart;
    uint8_t end = _settings.nightModeEnd;

    // Edge case: if start == end, night mode has zero duration, treat as disabled
    if (start == end) return false;

    // Handle overnight range (e.g., 22:00 - 07:00)
    if (start > end) {
        return (currentHour >= start || currentHour < end);
    }
    // Handle same-day range (e.g., 13:00 - 18:00)
    return (currentHour >= start && currentHour < end);
}

uint8_t Storage::getNightModeBrightness() {
    return _settings.nightModeBrightness;
}
