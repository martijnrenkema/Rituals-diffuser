#ifndef MQTT_HANDLER_H
#define MQTT_HANDLER_H

#include <Arduino.h>
#include "config.h"

#ifdef PLATFORM_ESP8266
    #include <ESP8266WiFi.h>
#else
    #include <WiFi.h>
#endif

#include <PubSubClient.h>

// Non-blocking publish states
enum class MqttPublishState {
    IDLE,
    // Discovery states
    DISC_FAN,
    DISC_INTERVAL_SWITCH,
    DISC_INTERVAL_ON,
    DISC_INTERVAL_OFF,
    DISC_REMAINING,
    DISC_RPM,
    DISC_WIFI,
    DISC_RUNTIME,
    DISC_UPDATE_AVAILABLE,
    DISC_LATEST_VERSION,
    DISC_CURRENT_VERSION,
    DISC_SCENT,           // RFID scent sensor
    DISC_CARTRIDGE,       // RFID cartridge present binary sensor
    DISC_DONE,
    // State publish states
    STATE_FAN,
    STATE_SPEED,
    STATE_PRESET,
    STATE_INTERVAL,
    STATE_INTERVAL_TIMES,
    STATE_REMAINING,
    STATE_RPM_WIFI,
    STATE_RUNTIME,
    STATE_UPDATE,
    STATE_SCENT,          // RFID scent state
    STATE_DONE
};

class MQTTHandler {
public:
    void begin();
    void loop();

    // Connection
    void connect(const char* host, uint16_t port, const char* user, const char* password);
    void disconnect();
    bool isConnected();

    // Publish the Home Assistant discovery again, e.g. after the device name
    // changed (non-blocking, picked up by loop())
    void requestDiscovery() { _discoveryPending = true; }

    void publishAvailability(bool online);

    // Request state publish (safe to call from any context, interrupt-safe)
    void requestStatePublish() {
        noInterrupts();
        _statePublishPending = true;
        interrupts();
    }

private:
    WiFiClient _wifiClient;
    PubSubClient _mqttClient;

    String _host;
    uint16_t _port = 1883;
    String _user;
    String _password;
    String _deviceId;

    unsigned long _lastReconnect = 0;
    // Backoff for failed broker connects: starts at MQTT_RECONNECT_INTERVAL,
    // doubles per failure up to 60s. connect() blocks ~3s per attempt, so
    // retrying every 5s forever would stall the main loop 60% of the time.
    unsigned long _reconnectInterval = 5000;
    unsigned long _lastStatePublish = 0;
    unsigned long _lastPublishStep = 0;
    bool _discoveryPublished = false;
    volatile bool _discoveryPending = false;     // requestDiscovery() called
    // Copy of _mqttClient.connected() for other tasks. connected() itself closes
    // the socket when the link is down, so only the main loop may call it.
    volatile bool _connected = false;
    volatile bool _statePublishPending = false;  // Flag for pending state publish request

    // Non-blocking state machine
    MqttPublishState _publishState = MqttPublishState::IDLE;
    static const unsigned long PUBLISH_STEP_DELAY = 50; // ms between publishes

    static void mqttCallback(char* topic, byte* payload, unsigned int length);
    static MQTTHandler* _instance;

    void handleMessage(const char* topic, const char* payload);
    void processPublishStateMachine();

    void publishFanDiscovery();
    void publishIntervalSwitchDiscovery();
    void publishIntervalOnTimeDiscovery();
    void publishIntervalOffTimeDiscovery();
    void publishRemainingTimeSensorDiscovery();
    void publishRPMSensorDiscovery();
    void publishWiFiSensorDiscovery();
    void publishTotalRuntimeSensorDiscovery();
    void publishUpdateAvailableBinarySensorDiscovery();
    void publishLatestVersionSensorDiscovery();
    void publishCurrentVersionSensorDiscovery();
    void publishScentSensorDiscovery();
    void publishCartridgeBinarySensorDiscovery();
};

extern MQTTHandler mqttHandler;

#endif // MQTT_HANDLER_H
