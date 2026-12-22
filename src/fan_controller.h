#ifndef FAN_CONTROLLER_H
#define FAN_CONTROLLER_H

#include <Arduino.h>
#include "config.h"

class FanController {
public:
    void begin();
    void loop();

    // Fan control
    void setSpeed(uint8_t percent);
    uint8_t getSpeed();
    void turnOn();
    void turnOff();
    bool isOn();

    // Timer
    void setTimer(uint16_t minutes);
    void cancelTimer();
    uint16_t getRemainingMinutes();
    bool isTimerActive();

    // Interval mode
    void setIntervalMode(bool enabled);
    bool isIntervalMode();
    // Plain ints: clamped to INTERVAL_MIN..INTERVAL_MAX here. A uint8_t would
    // wrap before the clamp (300 s became 44 s).
    void setIntervalTimes(int onSeconds, int offSeconds);
    uint8_t getIntervalOnTime();
    uint8_t getIntervalOffTime();

    // RPM (only available on ESP32 with tacho)
    uint16_t getRPM();

    // Fan output is on but the tachometer shows no rotation
    bool isStalled() { return _stalled; }

    // Auto-off failsafe: switch off after this many hours without interaction
    // (no effect while a timer is set)
    void setAutoOffHours(uint8_t hours);
    uint8_t getAutoOffHours() { return _autoOffHours; }
    // Minutes until the failsafe switches the fan off (0 = not pending)
    uint16_t getAutoOffRemainingMinutes();

    // PWM output is driving the fan right now (false when off, in an
    // interval pause, or during calibration/diagnostics)
    bool isOutputOn() { return _outputOn; }

    // Cartridge usage: full-speed seconds the fan has blown since the last
    // call (100% counts fully, 1% counts as zero, linear in between). The
    // remainder below one second is kept for the next call.
    uint32_t takeFullSpeedSeconds();

    // Runtime statistics
    uint32_t getSessionRuntimeMinutes();
    uint32_t getTotalRuntimeMinutes();
    // Store the runtime so far. Call before an intentional restart.
    void saveRuntime();

    // Callback for state changes
    typedef void (*StateChangeCallback)(bool on, uint8_t speed);
    void onStateChange(StateChangeCallback callback);

private:
    uint8_t _speed = 0;
    bool _isOn = false;

    // Timer (using start+duration for millis() overflow safety)
    unsigned long _timerStartTime = 0;
    unsigned long _timerDuration = 0;
    bool _timerActive = false;

    // Interval mode (using start+duration for millis() overflow safety)
    bool _intervalMode = false;
    uint8_t _intervalOnTime = 30;
    uint8_t _intervalOffTime = 30;
    unsigned long _intervalToggleStart = 0;
    unsigned long _intervalToggleDuration = 0;
    bool _intervalCurrentlyOn = true;

    // RPM measurement via tachometer (GPIO5/TP17)
    static volatile uint32_t _tachoCount;
    static void IRAM_ATTR tachoISR();
    unsigned long _lastRpmCalc = 0;
    uint16_t _rpm = 0;

    // Auto-off failsafe
    uint8_t _autoOffHours = AUTO_OFF_DEFAULT_HOURS;
    unsigned long _lastInteraction = 0;
    void touch() { _lastInteraction = millis(); }

    // Stall detection
    bool _outputOn = false;             // PWM output is driving the fan
    unsigned long _outputOnSince = 0;
    uint8_t _lowRpmSamples = 0;
    bool _stalled = false;
    void checkStall();

    // Cartridge usage: weighted drive time in ms * (percent - 1)
    uint64_t _usageWeightedMs = 0;
    unsigned long _lastUsageTick = 0;
    uint8_t _outputPercent = 0;
    void accumulateUsage(unsigned long now);

    // Soft start
    unsigned long _softStartTime = 0;
    uint8_t _softStartTarget = 0;

    // Runtime tracking
    unsigned long _sessionStartTime = 0;
    unsigned long _lastRuntimeSave = 0;
    uint32_t _runtimeCarryMs = 0;  // Part of a minute left over from the previous session

    // Callback
    StateChangeCallback _stateCallback = nullptr;

    void applyPWM(uint8_t percent);
    void writePWM(uint8_t value);       // Raw duty cycle to the pin
    // Speed the output should have now: 0 when off or in an interval pause
    uint8_t targetPercent() { return (_isOn && (!_intervalMode || _intervalCurrentlyOn)) ? _speed : 0; }
    void notifyStateChange();
    void updateRuntimeStats();
    void storeRuntime(unsigned long now);

public:
    // Debug/diagnostic functions
    void setRawPWM(uint8_t value);      // Set raw 0-255 PWM value
    void setInvertPWM(bool invert);     // Invert PWM signal
    bool isInvertPWM() { return _invertPWM; }
    uint8_t getCurrentPWMValue() { return _currentPWM; }

    // Calibration
    void startCalibration();            // Start auto-calibration
    bool isCalibrating() { return _calibrating; }
    uint8_t getMinPWM() { return _minPWM; }
    void setMinPWM(uint8_t value);      // Manually set minimum PWM

private:
    bool _invertPWM = false;
    uint8_t _currentPWM = 0;

    // Calibration
    void runCalibration(unsigned long now);
    void endCalibration();
    bool _calibrating = false;
    bool _calibrationSpinDown = false;  // Waiting for a running fan to stop
    unsigned long _calibrationSteadySince = 0;  // Uninterrupted rotation since (0 = not turning)
    uint8_t _calibrationPWM = 0;
    unsigned long _calibrationStart = 0;
    unsigned long _lastCalibrationStep = 0;
    uint8_t _minPWM = 0;                // Minimum PWM to start fan (stored in NVS)
};

extern FanController fanController;

#endif // FAN_CONTROLLER_H
