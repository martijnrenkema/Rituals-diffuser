#include "update_checker.h"
#include "config.h"
#include "logger.h"
#include <ArduinoJson.h>

#ifdef PLATFORM_ESP8266
    #include <ESP8266WiFi.h>
    #include <ESP8266HTTPClient.h>
    #include <WiFiClientSecure.h>
#else
    #include <WiFi.h>
    #include <HTTPClient.h>
    #include <WiFiClientSecure.h>
    #include <Update.h>
    #include "filesystem.h"
    #include "fan_controller.h"
    #include "led_controller.h"
    #include "mqtt_handler.h"
    #include "state_lock.h"

    // From main.cpp
    extern volatile bool otaInProgress;
    extern void updateLedStatus();
    extern void saveBeforeRestart();
#endif

UpdateChecker updateChecker;

// GitHub API endpoint
static const char* GITHUB_API_URL = "https://api.github.com/repos/" UPDATE_GITHUB_REPO "/releases/latest";
static const char* GITHUB_RELEASES_URL = "https://github.com/" UPDATE_GITHUB_REPO "/releases";

void UpdateChecker::begin() {
    // Store boot time for overflow-safe first check timing
    _bootTime = millis();

    // Initialize current version
    strlcpy(_info.currentVersion, FIRMWARE_VERSION, sizeof(_info.currentVersion));
    memset(_info.latestVersion, 0, sizeof(_info.latestVersion));
#ifndef PLATFORM_ESP8266
    memset(_info.downloadUrl, 0, sizeof(_info.downloadUrl));
    memset(_info.spiffsUrl, 0, sizeof(_info.spiffsUrl));
#endif
    memset(_info.releaseUrl, 0, sizeof(_info.releaseUrl));
    memset(_info.errorMessage, 0, sizeof(_info.errorMessage));
    _info.available = false;
    _info.lastCheckTime = 0;
    _info.downloadProgress = 0;

    // Set release URL to default
    strlcpy(_info.releaseUrl, GITHUB_RELEASES_URL, sizeof(_info.releaseUrl));

    logger.info("Update checker initialized");
}

void UpdateChecker::loop() {
    // Handle requested check
    if (_checkRequested && _state == UpdateCheckState::IDLE) {
        _checkRequested = false;
        // Counts as a check: the automatic one waits a full interval again
        _lastAutoCheck = millis() | 1;  // Never 0 (= "not checked yet")
        performCheck();
    }

    // Auto-check logic (only when WiFi connected). A failed check leaves the
    // state at ERROR; that must not stop the automatic retries.
    bool failed = _state == UpdateCheckState::ERROR;
    if ((_state == UpdateCheckState::IDLE || failed) && WiFi.status() == WL_CONNECTED) {
        unsigned long now = millis();
        bool shouldAutoCheck = false;
        const unsigned long RETRY_INTERVAL = 3600000UL;  // After a failure: 1 hour

#ifdef PLATFORM_ESP8266
        // ESP8266: First check 15 seconds after boot, when more heap is available
        // (before MQTT/web fully started). On failure, retry once per hour - we cannot
        // afford a tight retry loop because BearSSL needs ~15KB free heap for TLS.
        // Skip periodic checks once successful: not enough RAM for repeated TLS handshakes.
        // Note: we use _hasSucceededOnce instead of comparing _info.lastCheckTime to 0,
        // because millis() can wrap around to 0 after ~49.7 days of uptime.
        if (_lastAutoCheck == 0) {
            if (now - _bootTime >= 15000) {
                shouldAutoCheck = true;
            }
        } else if (!_hasSucceededOnce && (now - _lastAutoCheck >= RETRY_INTERVAL)) {
            // Previous attempt failed - retry
            shouldAutoCheck = true;
        }
#else
        // ESP32: Check 2 minutes after boot, then every 24 hours (after a
        // failed check: every hour until it works again)
        if (_lastAutoCheck == 0) {
            if (now - _bootTime >= 120000) {
                shouldAutoCheck = true;
            }
        } else if (now - _lastAutoCheck >= (failed ? RETRY_INTERVAL : UPDATE_CHECK_INTERVAL)) {
            shouldAutoCheck = true;
        }
#endif

        if (shouldAutoCheck) {
            _lastAutoCheck = now | 1;  // Never 0 (= "not checked yet")
            performCheck();
        }
    }

    #ifndef PLATFORM_ESP8266
    // Handle OTA update request
    if (_otaRequested && (_state == UpdateCheckState::IDLE || _state == UpdateCheckState::ERROR)) {
        _otaRequested = false;
        performOTAUpdate();
    }
    #endif
}

void UpdateChecker::checkForUpdates() {
    if (_state == UpdateCheckState::CHECKING || _state == UpdateCheckState::DOWNLOADING) {
        logger.warn("Update check already in progress");
        return;
    }
    if (_state == UpdateCheckState::ERROR) {
        _state = UpdateCheckState::IDLE;
    }
    _checkRequested = true;
}

void UpdateChecker::performCheck() {
    if (WiFi.status() != WL_CONNECTED) {
        strlcpy(_info.errorMessage, "WiFi not connected", sizeof(_info.errorMessage));
        _state = UpdateCheckState::ERROR;
        if (_stateCallback) _stateCallback();
        return;
    }

#ifdef PLATFORM_ESP8266
    // ESP8266: Check if we have enough memory for BearSSL TLS handshake
    uint32_t freeHeap = ESP.getFreeHeap();
    logger.infof("Free heap for update check: %lu bytes", (unsigned long)freeHeap);

    // BearSSL needs ~12-15KB, plus the 1.5KB JSON doc and HTTP buffers (~2KB),
    // so 18KB is a more realistic floor than 15KB.
    if (freeHeap < 18000) {
        snprintf(_info.errorMessage, sizeof(_info.errorMessage), "Low memory (%lu bytes)", (unsigned long)freeHeap);
        logger.warnf("Update check skipped: only %lu bytes free", (unsigned long)freeHeap);
        _state = UpdateCheckState::ERROR;
        if (_stateCallback) _stateCallback();
        return;
    }
#endif

    _state = UpdateCheckState::CHECKING;
    memset(_info.errorMessage, 0, sizeof(_info.errorMessage));
    if (_stateCallback) _stateCallback();

    logger.info("Checking for updates...");

    if (fetchGitHubRelease()) {
        _info.lastCheckTime = millis();
        _hasSucceededOnce = true;
        if (_info.available) {
            logger.infof("Update available: v%s", _info.latestVersion);
        } else {
            logger.info("Firmware is up to date");
        }
        _state = UpdateCheckState::IDLE;
        if (_stateCallback) _stateCallback();
    } else {
        logger.warnf("Update check failed: %s", _info.errorMessage);
        _state = UpdateCheckState::ERROR;
        if (_stateCallback) _stateCallback();
        // Stay in ERROR until next manual check
    }
}

bool UpdateChecker::fetchGitHubRelease() {
    WiFiClientSecure client;

    #ifdef PLATFORM_ESP8266
    // ESP8266 has limited RAM (~80KB) - reduce BearSSL buffers from default 16KB
    // This prevents OOM when making HTTPS requests
    client.setBufferSizes(1024, 512);
    client.setInsecure();  // Skip certificate verification
    client.setTimeout(UPDATE_CHECK_TIMEOUT);
    logger.infof("Free heap: %d bytes", ESP.getFreeHeap());
    #else
    client.setInsecure();  // Skip certificate verification
    client.setTimeout(UPDATE_CHECK_TIMEOUT / 1000);  // ESP32 uses seconds
    #endif

    HTTPClient http;
    http.setTimeout(UPDATE_CHECK_TIMEOUT);
    http.setUserAgent("ESP-Rituals-Diffuser/" FIRMWARE_VERSION);
    http.useHTTP10(true);  // Force Content-Length (no chunked), enables stream parsing
    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);

    if (!http.begin(client, GITHUB_API_URL)) {
        strlcpy(_info.errorMessage, "HTTP begin failed", sizeof(_info.errorMessage));
        return false;
    }

    // GitHub API requires Accept header
    http.addHeader("Accept", "application/vnd.github.v3+json");

    int httpCode = http.GET();

    if (httpCode != HTTP_CODE_OK) {
        if (httpCode == 403) {
            strlcpy(_info.errorMessage, "Rate limited", sizeof(_info.errorMessage));
        } else if (httpCode == 404) {
            strlcpy(_info.errorMessage, "No releases found", sizeof(_info.errorMessage));
        } else if (httpCode < 0) {
            snprintf(_info.errorMessage, sizeof(_info.errorMessage), "Connection failed: %d", httpCode);
        } else {
            snprintf(_info.errorMessage, sizeof(_info.errorMessage), "HTTP error: %d", httpCode);
        }
        http.end();
        return false;
    }

    // Parse JSON directly from HTTP stream
    // Avoids allocating full response (~10KB) as String - critical for ESP8266
    StaticJsonDocument<200> filter;
    filter["tag_name"] = true;
    filter["html_url"] = true;
#ifdef PLATFORM_ESP8266
    // No auto-update on ESP8266: skip the asset list (6 names + long URLs).
    // Keeps heap free during the TLS session, where ESP8266 is tightest.
    DynamicJsonDocument doc(384);
#else
    filter["assets"][0]["name"] = true;
    filter["assets"][0]["browser_download_url"] = true;
    // ~200 bytes per release file. Six files need ~1.2 KB; leave room for more,
    // because a document that is too small fails every update check.
    DynamicJsonDocument doc(3072);
#endif
    WiFiClient* stream = http.getStreamPtr();
    DeserializationError err = deserializeJson(doc, *stream, DeserializationOption::Filter(filter));
    http.end();

    if (err) {
        snprintf(_info.errorMessage, sizeof(_info.errorMessage), "JSON error: %s", err.c_str());
        return false;
    }

    // Get tag_name (e.g., "v1.6.0")
    const char* tagName = doc["tag_name"];
    if (!tagName || strlen(tagName) == 0) {
        strlcpy(_info.errorMessage, "No tag_name in response", sizeof(_info.errorMessage));
        return false;
    }

    // Strip 'v' prefix if present
    const char* versionStr = tagName;
    if (versionStr[0] == 'v' || versionStr[0] == 'V') {
        versionStr++;
    }
    strlcpy(_info.latestVersion, versionStr, sizeof(_info.latestVersion));

    // Store release URL
    const char* htmlUrl = doc["html_url"];
    if (htmlUrl) {
        strlcpy(_info.releaseUrl, htmlUrl, sizeof(_info.releaseUrl));
    }

    // Compare versions
    _info.available = compareVersions(_info.latestVersion, _info.currentVersion) > 0;

    // Find firmware and SPIFFS download URLs (for ESP32 auto-update)
    #ifndef PLATFORM_ESP8266
    JsonArray assets = doc["assets"];
    for (JsonObject asset : assets) {
        const char* name = asset["name"];
        if (name) {
            const char* downloadUrl = asset["browser_download_url"];
            if (downloadUrl) {
                #ifdef ESP32C3_SUPERMINI
                // ESP32-C3: Look for esp32c3 binaries
                if (strstr(name, "firmware") != nullptr && strstr(name, "esp32c3") != nullptr) {
                    strlcpy(_info.downloadUrl, downloadUrl, sizeof(_info.downloadUrl));
                }
                else if (strstr(name, "spiffs") != nullptr && strstr(name, "esp32c3") != nullptr) {
                    strlcpy(_info.spiffsUrl, downloadUrl, sizeof(_info.spiffsUrl));
                }
                #else
                // Standard ESP32: Look for esp32 binaries but NOT esp32c3
                if (strstr(name, "firmware") != nullptr && strstr(name, "esp32") != nullptr && strstr(name, "esp32c3") == nullptr) {
                    strlcpy(_info.downloadUrl, downloadUrl, sizeof(_info.downloadUrl));
                }
                else if (strstr(name, "spiffs") != nullptr && strstr(name, "esp32") != nullptr && strstr(name, "esp32c3") == nullptr) {
                    strlcpy(_info.spiffsUrl, downloadUrl, sizeof(_info.spiffsUrl));
                }
                #endif
            }
        }
    }
    #endif

    return true;
}

int UpdateChecker::compareVersions(const char* v1, const char* v2) {
    // Parse semantic version: MAJOR.MINOR.PATCH
    int major1 = 0, minor1 = 0, patch1 = 0;
    int major2 = 0, minor2 = 0, patch2 = 0;

    sscanf(v1, "%d.%d.%d", &major1, &minor1, &patch1);
    sscanf(v2, "%d.%d.%d", &major2, &minor2, &patch2);

    if (major1 != major2) return major1 - major2;
    if (minor1 != minor2) return minor1 - minor2;
    return patch1 - patch2;
}

// ESP32-specific OTA update from GitHub
#ifndef PLATFORM_ESP8266

void UpdateChecker::startOTAUpdate() {
    if (_state == UpdateCheckState::CHECKING || _state == UpdateCheckState::DOWNLOADING) {
        logger.warn("Cannot start OTA: busy");
        return;
    }
    if (!_info.available) {
        strlcpy(_info.errorMessage, "No update available", sizeof(_info.errorMessage));
        return;
    }
    if (strlen(_info.downloadUrl) == 0) {
        strlcpy(_info.errorMessage, "No download URL", sizeof(_info.errorMessage));
        return;
    }

    _otaRequested = true;
}

bool UpdateChecker::downloadAndInstall(const char* url, int updateType, const char* label) {
    _bytesWritten = 0;
    logger.infof("Downloading %s from: %s", label, url);

    WiFiClientSecure client;
    client.setInsecure();
    client.setTimeout(60);

    HTTPClient http;
    http.setTimeout(60000);
    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);

    if (!http.begin(client, url)) {
        snprintf(_info.errorMessage, sizeof(_info.errorMessage), "%s: HTTP begin failed", label);
        return false;
    }

    int httpCode = http.GET();
    if (httpCode != HTTP_CODE_OK) {
        snprintf(_info.errorMessage, sizeof(_info.errorMessage), "%s failed: %d", label, httpCode);
        http.end();
        return false;
    }

    int contentLength = http.getSize();
    if (contentLength <= 0) {
        snprintf(_info.errorMessage, sizeof(_info.errorMessage), "%s: invalid size", label);
        http.end();
        return false;
    }

    logger.infof("%s size: %d bytes", label, contentLength);

    if (!Update.begin(contentLength, updateType)) {
        snprintf(_info.errorMessage, sizeof(_info.errorMessage), "%s begin failed: %s", label, Update.errorString());
        http.end();
        return false;
    }

    WiFiClient* stream = http.getStreamPtr();
    uint8_t buffer[1024];
    size_t written = 0;
    size_t lastProgress = 0;
    unsigned long lastDataTime = millis();
    const unsigned long OTA_STREAM_TIMEOUT = 30000;

    while (http.connected() && written < (size_t)contentLength) {
        // The main loop stands still during the download: keep the LED blinking
        {
            StateLock lock(10);  // Skip a frame rather than hold up the download
            if (lock.locked()) ledController.loop();
        }

        size_t available = stream->available();
        if (available > 0) {
            size_t toRead = min(available, sizeof(buffer));
            size_t bytesRead = stream->readBytes(buffer, toRead);

            yield();

            if (Update.write(buffer, bytesRead) != bytesRead) {
                snprintf(_info.errorMessage, sizeof(_info.errorMessage), "%s write failed", label);
                Update.abort();
                http.end();
                return false;
            }

            written += bytesRead;
            _bytesWritten = written;
            lastDataTime = millis();
            _info.downloadProgress = (written * 100) / contentLength;

            if (_info.downloadProgress >= lastProgress + 10) {
                lastProgress = _info.downloadProgress;
                logger.infof("%s progress: %d%%", label, _info.downloadProgress);
                if (_stateCallback) _stateCallback();
            }

            yield();
        } else {
            if (millis() - lastDataTime > OTA_STREAM_TIMEOUT) {
                snprintf(_info.errorMessage, sizeof(_info.errorMessage), "%s timeout", label);
                Update.abort();
                http.end();
                return false;
            }
            delay(10);
        }
        yield();
    }

    http.end();

    if (written != (size_t)contentLength) {
        snprintf(_info.errorMessage, sizeof(_info.errorMessage), "%s incomplete", label);
        Update.abort();
        return false;
    }

    if (!Update.end(true)) {
        snprintf(_info.errorMessage, sizeof(_info.errorMessage), "%s end failed: %s", label, Update.errorString());
        return false;
    }

    logger.infof("%s complete!", label);
    return true;
}

void UpdateChecker::performOTAUpdate() {
    _state = UpdateCheckState::DOWNLOADING;
    _info.downloadProgress = 0;
    memset(_info.errorMessage, 0, sizeof(_info.errorMessage));
    if (_stateCallback) _stateCallback();

    // The main loop (timer, interval mode, auto-off, MQTT) doesn't run during
    // the download: turn the fan off, say goodbye to the broker, and show the
    // update on the LED. otaInProgress also keeps web uploads out.
    {
        StateLock lock;
        otaInProgress = true;
        fanController.turnOff();
        mqttHandler.disconnect();
        updateLedStatus();
    }

    // Step 1: Download and install firmware
    if (!downloadAndInstall(_info.downloadUrl, U_FLASH, "Firmware")) {
        // Stay in ERROR so the web interface can show what went wrong; a new
        // check or install attempt clears it
        logger.warnf("Update failed: %s", _info.errorMessage);
        _info.downloadProgress = 0;
        _state = UpdateCheckState::ERROR;
        {
            StateLock lock;
            otaInProgress = false;
            updateLedStatus();
        }
        if (_stateCallback) _stateCallback();
        return;
    }

    // Step 2: Download and install SPIFFS (if URL available)
    if (strlen(_info.spiffsUrl) > 0) {
        _info.downloadProgress = 0;
        if (_stateCallback) _stateCallback();

        // Unmount and mark the partition; a failed or interrupted download
        // leaves it erased (recovery page) instead of half-written
        fsUpdateStart();
        bool fsOk = downloadAndInstall(_info.spiffsUrl, U_SPIFFS, "SPIFFS");
        fsUpdateEnd(fsOk, _bytesWritten);
        if (!fsOk) {
            // SPIFFS failed, but firmware was already installed
            // Log warning but still restart to apply firmware
            logger.warn("SPIFFS update failed, but firmware was installed");
        }
    }

    logger.info("OTA update complete! Restarting...");
    _info.downloadProgress = 100;
    if (_stateCallback) _stateCallback();

    {
        StateLock lock;
        saveBeforeRestart();
    }
    delay(1000);
    ESP.restart();
}

#endif // !PLATFORM_ESP8266
