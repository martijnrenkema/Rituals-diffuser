#include "wifi_manager.h"
#include "config.h"
#include "storage.h"
#include "logger.h"

// WiFi library is included via wifi_manager.h

WiFiManager wifiManager;

void WiFiManager::begin() {
    _ssid[0] = '\0';
    _password[0] = '\0';
    generateAPName();
    // DHCP hostname, so the router lists the diffuser by name. Must be set
    // before the station interface starts.
#ifdef PLATFORM_ESP8266
    WiFi.hostname(OTA_HOSTNAME);
#else
    WiFi.setHostname(OTA_HOSTNAME);
#endif
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);

#if defined(ESP32)
    // Maximize WiFi range: set TX power to maximum (19.5 dBm)
    WiFi.setTxPower(WIFI_POWER_19_5dBm);
    // Disable WiFi power saving for more stable connection. Through setSleep():
    // the framework applies its own setting (default: power saving on) every
    // time the station starts, which would undo a direct esp_wifi_set_ps()
    // after AP mode.
    WiFi.setSleep(WIFI_PS_NONE);
    Serial.println("[WIFI] TX power set to max, power saving disabled");
    // With several APs broadcasting the same SSID, the default fast scan joins
    // the first match found (lowest channel), not the strongest one. Scan all
    // channels and pick the AP with the best signal instead.
    WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);
    WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);
#endif

    // Check if WiFi is already connected (can happen after OTA update/restart
    // when SDK auto-reconnects faster than our state machine)
    if (WiFi.status() == WL_CONNECTED) {
        Serial.println("[WIFI] Already connected (SDK auto-reconnect)");
        Serial.printf("[WIFI] IP: %s\n", WiFi.localIP().toString().c_str());
        _state = WifiStatus::CONNECTED;
        // Note: callback not called here as it's not registered yet in setup()
    }

    Serial.println("[WIFI] Manager initialized");
}

void WiFiManager::loop() {
    unsigned long now = millis();

    switch (_state) {
        case WifiStatus::CONNECTING:
            if (WiFi.status() == WL_CONNECTED) {
                _reconnectAttempts = 0;
                setState(WifiStatus::CONNECTED);
                Serial.printf("[WIFI] Connected to %s\n", _ssid);
                Serial.printf("[WIFI] IP: %s\n", WiFi.localIP().toString().c_str());
                Serial.printf("[WIFI] AP: %s (ch %d), RSSI: %d dBm\n",
                              WiFi.BSSIDstr().c_str(), (int)WiFi.channel(), (int)WiFi.RSSI());
                logger.infof("WiFi connected: %s (%s) via %s, %d dBm", _ssid,
                             WiFi.localIP().toString().c_str(), WiFi.BSSIDstr().c_str(), (int)WiFi.RSSI());
            } else if (now - _connectStartTime >= WIFI_CONNECT_TIMEOUT) {
                _reconnectAttempts++;
                Serial.printf("[WIFI] Connection timeout (attempt %d/%d)\n", _reconnectAttempts, MAX_RECONNECT_ATTEMPTS);
                logger.warnf("WiFi timeout (attempt %d/%d)", _reconnectAttempts, MAX_RECONNECT_ATTEMPTS);

                if (_reconnectAttempts >= MAX_RECONNECT_ATTEMPTS) {
                    Serial.println("[WIFI] Max attempts reached, starting AP mode as fallback");
                    logger.error("WiFi max attempts reached, starting AP mode");
                    startAP();
                } else {
                    setState(WifiStatus::DISCONNECTED);
                    _lastReconnectAttempt = now;
                }
            }
            break;

        case WifiStatus::CONNECTED:
            if (WiFi.status() != WL_CONNECTED) {
                Serial.println("[WIFI] Connection lost, will attempt reconnect");
                logger.error("WiFi connection lost");
                setState(WifiStatus::DISCONNECTED);
                _lastReconnectAttempt = now;
            }
            else {
                checkRoaming(now);
            }
            break;

        case WifiStatus::DISCONNECTED:
            // The SDK auto-reconnect often restores the link before our own
            // retry interval expires - pick that up immediately
            if (WiFi.status() == WL_CONNECTED) {
                _reconnectAttempts = 0;
                setState(WifiStatus::CONNECTED);
                Serial.printf("[WIFI] Reconnected (SDK auto-reconnect), IP: %s\n", WiFi.localIP().toString().c_str());
                logger.info("WiFi reconnected");
            } else if (now - _lastReconnectAttempt >= WIFI_RECONNECT_INTERVAL) {
                if (_ssid[0] != '\0') {
                    Serial.println("[WIFI] Attempting reconnect...");
                    connect(_ssid, _password);
                } else {
                    // No network configured and the AP failed to start: keep
                    // trying, it is the only way to set the diffuser up
                    startAP();
                }
            }
            break;

        case WifiStatus::AP_MODE:
            // Start DNS server on first loop iteration (after webserver is ready)
            if (!_dnsStarted) {
                _dnsServer.start(DNS_PORT, "*", WiFi.softAPIP());
                _dnsStarted = true;
                Serial.println("[WIFI] DNS server started for captive portal");
            }

            // Process DNS requests for captive portal
            _dnsServer.processNextRequest();

            // Periodically try to reconnect to saved WiFi while in AP mode
            if (_ssid[0] != '\0' && now - _lastAPRetry >= AP_RETRY_INTERVAL) {
                _lastAPRetry = now;
                Serial.println("[WIFI] AP mode: trying saved WiFi in background...");
                // Switch to AP_STA mode to allow WiFi connection while keeping AP active
                WiFi.mode(WIFI_AP_STA);
                WiFi.begin(_ssid, _password);
                _apRetryConnectStart = now;  // Use separate timestamp for AP retry
            }

            // Check if background reconnect succeeded or timed out
            if (WiFi.status() == WL_CONNECTED) {
                Serial.println("[WIFI] Reconnected to WiFi!");
                Serial.printf("[WIFI] IP: %s\n", WiFi.localIP().toString().c_str());
                logger.infof("WiFi reconnected from AP: %s", WiFi.localIP().toString().c_str());
                _reconnectAttempts = 0;
                stopAP();
                setState(WifiStatus::CONNECTED);
            } else if (WiFi.getMode() == WIFI_AP_STA && now - _apRetryConnectStart >= 30000) {
                // Background reconnect timed out after 30s, switch back to pure AP mode
                Serial.println("[WIFI] Background reconnect timeout, staying in AP mode");
                WiFi.mode(WIFI_AP);
            }
            break;
    }
}

void WiFiManager::connect(const char* ssid, const char* password) {
    strncpy(_ssid, ssid, sizeof(_ssid) - 1);
    _ssid[sizeof(_ssid) - 1] = '\0';
    strncpy(_password, password, sizeof(_password) - 1);
    _password[sizeof(_password) - 1] = '\0';

    // Stop AP if running
    if (_state == WifiStatus::AP_MODE) {
        stopAP();
    }

    // Check if already connected to this network (common after OTA/restart)
    if (WiFi.status() == WL_CONNECTED && WiFi.SSID() == ssid) {
        Serial.printf("[WIFI] Already connected to %s\n", ssid);
        Serial.printf("[WIFI] IP: %s\n", WiFi.localIP().toString().c_str());
        setState(WifiStatus::CONNECTED);
        return;
    }

    WiFi.mode(WIFI_STA);
    WiFi.begin(ssid, password);

    _connectStartTime = millis();
    setState(WifiStatus::CONNECTING);
    Serial.printf("[WIFI] Connecting to %s...\n", ssid);
}

void WiFiManager::disconnect() {
    WiFi.disconnect();
    setState(WifiStatus::DISCONNECTED);
    Serial.println("[WIFI] Disconnected");
}

void WiFiManager::eraseCredentials() {
#ifdef PLATFORM_ESP8266
    // Only stored by early firmware versions (persistent mode was on then)
    WiFi.persistent(true);
    WiFi.disconnect(false, true);
#else
    WiFi.eraseAP();  // The ESP32 driver keeps its own copy in NVS
#endif
}

bool WiFiManager::isConnected() {
    return _state == WifiStatus::CONNECTED && WiFi.status() == WL_CONNECTED;
}

void WiFiManager::startAP() {
    // Disconnect any existing connections first
    WiFi.disconnect(true);
    delay(100);

    // Use pure AP mode for better compatibility on ESP8266
    WiFi.mode(WIFI_AP);
    delay(100);  // ESP8266 needs time after mode change

    // Configure AP with explicit IP settings for reliability
    IPAddress apIP(192, 168, 4, 1);
    IPAddress gateway(192, 168, 4, 1);
    IPAddress subnet(255, 255, 255, 0);
    WiFi.softAPConfig(apIP, gateway, subnet);

    const char* apPassword = storage.getAPPassword();

    // Start the AP
    bool apStarted = WiFi.softAP(_apName, apPassword, 1, false, 4);

    if (!apStarted) {
        Serial.println("[WIFI] ERROR: Failed to start AP!");
        logger.error("Failed to start AP");
        apFailed();
        return;
    }

    // Wait for AP to be fully ready
    delay(500);

    // Verify AP IP is valid before starting DNS
    IPAddress currentIP = WiFi.softAPIP();
    if (currentIP == IPAddress(0, 0, 0, 0)) {
        Serial.println("[WIFI] ERROR: AP IP is 0.0.0.0!");
        logger.error("AP IP invalid");
        apFailed();
        return;
    }

    // Start the background-retry interval now. Without this, the first loop
    // iteration after >5 min uptime would immediately reconnect to the saved
    // network and tear down the AP the user just opened with the button.
    _lastAPRetry = millis();

    setState(WifiStatus::AP_MODE);
    Serial.printf("[WIFI] AP started: %s\n", _apName);
    Serial.printf("[WIFI] AP Password: %s\n", apPassword);
    Serial.printf("[WIFI] AP IP: %s\n", currentIP.toString().c_str());
    logger.infof("AP mode started: %s", _apName);

    // DNS server will be started after webserver is ready (in main.cpp)
    // This prevents race condition where DNS redirects before webserver is listening
}

// Leave the current state, or the connect timeout that led here fires again on
// every loop. The normal reconnect interval decides when to try again.
void WiFiManager::apFailed() {
    _lastReconnectAttempt = millis();
    setState(WifiStatus::DISCONNECTED);
}

void WiFiManager::stopAP() {
    _dnsServer.stop();
    _dnsStarted = false;
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_STA);
    Serial.println("[WIFI] AP stopped");
}

bool WiFiManager::isAPMode() {
    return _state == WifiStatus::AP_MODE;
}

WifiStatus WiFiManager::getState() {
    return _state;
}

String WiFiManager::getSSID() {
    if (_state == WifiStatus::AP_MODE) {
        return String(_apName);
    }
    return WiFi.SSID();
}

String WiFiManager::getIP() {
    if (_state == WifiStatus::AP_MODE) {
        return WiFi.softAPIP().toString();
    }
    return WiFi.localIP().toString();
}

int8_t WiFiManager::getRSSI() {
    if (_state == WifiStatus::CONNECTED) {
        return WiFi.RSSI();
    }
    return 0;
}

String WiFiManager::getBSSID() {
    if (_state == WifiStatus::CONNECTED) {
        return WiFi.BSSIDstr();
    }
    return String();
}

int32_t WiFiManager::getChannel() {
    if (_state == WifiStatus::CONNECTED) {
        return WiFi.channel();
    }
    return 0;
}

// Periodically look for a clearly stronger AP with the same SSID while the
// current signal is weak. Neither the ESP32 nor the ESP8266 roams on its own:
// once associated it stays with the same AP until the link drops completely.
void WiFiManager::checkRoaming(unsigned long now) {
    extern volatile bool otaInProgress;

    if (_roamScanActive) {
        int16_t n = WiFi.scanComplete();
        if (n == WIFI_SCAN_RUNNING) return;
        _roamScanActive = false;
        if (n < 0) return;  // scan failed

        int8_t currentRssi = WiFi.RSSI();
        const uint8_t* bssidPtr = WiFi.BSSID();
        if (bssidPtr == nullptr) {  // Connection just dropped
            WiFi.scanDelete();
            return;
        }
        uint8_t currentBssid[6];
        memcpy(currentBssid, bssidPtr, 6);

        int best = -1;
        int32_t bestRssi = -127;
        for (int16_t i = 0; i < n; i++) {
            if (WiFi.SSID(i) != _ssid) continue;
            if (memcmp(WiFi.BSSID(i), currentBssid, 6) == 0) continue;
            if (WiFi.RSSI(i) > bestRssi) {
                bestRssi = WiFi.RSSI(i);
                best = i;
            }
        }

        if (best >= 0 && !otaInProgress && bestRssi >= currentRssi + WIFI_ROAM_MIN_GAIN) {
            uint8_t bssid[6];
            memcpy(bssid, WiFi.BSSID(best), 6);
            int32_t channel = WiFi.channel(best);
            Serial.printf("[WIFI] Roaming: %d dBm -> %s (ch %d, %d dBm)\n",
                          currentRssi, WiFi.BSSIDstr(best).c_str(), (int)channel, (int)bestRssi);
            logger.infof("WiFi roaming to %s (%d -> %d dBm)",
                         WiFi.BSSIDstr(best).c_str(), currentRssi, (int)bestRssi);
            WiFi.scanDelete();
#ifdef PLATFORM_ESP8266
            // The ESP8266 begin() does not leave the current AP by itself.
            // Use the SDK call: WiFi.disconnect() would also erase the
            // stored credentials.
            wifi_station_disconnect();
#endif
            // A config with a different BSSID makes begin() join the requested
            // AP (on ESP32 it also drops the current one). If that AP fails,
            // the normal reconnect path calls begin() without BSSID again.
            WiFi.begin(_ssid, _password, channel, bssid);
            _connectStartTime = now;
            setState(WifiStatus::CONNECTING);
            return;
        }
        WiFi.scanDelete();
        return;
    }

    if (otaInProgress) return;
    if (now - _connectedSince < WIFI_ROAM_SETTLE_TIME) return;
    if (now - _lastRoamCheck < WIFI_ROAM_CHECK_INTERVAL) return;
    _lastRoamCheck = now;

    if (WiFi.RSSI() >= WIFI_ROAM_RSSI_THRESHOLD) return;

#ifdef PLATFORM_ESP8266
    // Scan results are kept on the heap until scanDelete()
    if (ESP.getFreeHeap() < 8192) return;
    // Async scan (the ESP8266 has no per-channel dwell time setting)
    if (WiFi.scanNetworks(true, false) == WIFI_SCAN_RUNNING) {
        _roamScanActive = true;
    }
#else
    // Async scan; a short dwell time per channel keeps the interruption of
    // the current connection small
    if (WiFi.scanNetworks(true, false, false, 120) == WIFI_SCAN_RUNNING) {
        _roamScanActive = true;
    }
#endif
}

String WiFiManager::getMacAddress() {
    return WiFi.macAddress();
}

String WiFiManager::getAPName() {
    return String(_apName);
}

void WiFiManager::onStateChange(StateChangeCallback callback) {
    _callback = callback;
}

void WiFiManager::setState(WifiStatus state) {
    if (_state != state) {
        _state = state;
        if (state == WifiStatus::CONNECTED) {
            _connectedSince = millis();
        } else if (_roamScanActive) {
            WiFi.scanDelete();
            _roamScanActive = false;
        }
        if (_callback) {
            _callback(state);
        }
    }
}

void WiFiManager::generateAPName() {
    uint8_t mac[6];
    WiFi.macAddress(mac);
    char suffix[5];
    snprintf(suffix, sizeof(suffix), "%02X%02X", mac[4], mac[5]);
    snprintf(_apName, sizeof(_apName), "%s%s", WIFI_AP_SSID_PREFIX, suffix);
}
