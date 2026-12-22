#ifndef LOGGER_H
#define LOGGER_H

#include <Arduino.h>

// Platform detection
#ifdef ESP8266
    #define PLATFORM_ESP8266
#endif

// Log levels
enum class LogLevel {
    INFO,
    WARN,
    ERROR
};

// ESP8266 has limited RAM (~80KB), reduce buffer sizes to prevent OOM
// Reduced from 30 to 20 entries to save 480 bytes (10 * 48 bytes per entry)
#ifdef PLATFORM_ESP8266
    #define MAX_LOG_ENTRIES 20
    #define LOG_MESSAGE_SIZE 48
#else
    #define MAX_LOG_ENTRIES 100
    #define LOG_MESSAGE_SIZE 80
#endif

// Single log entry
struct LogEntry {
    time_t epochTime;          // Unix timestamp (0 if NTP not synced)
    unsigned long uptimeMs;    // millis() at log time (for relative time if no NTP)
    LogLevel level;
    char message[LOG_MESSAGE_SIZE];  // Truncated to save memory
};

// Log file path
#define LOG_FILE_PATH "/logs.bin"

class Logger {
public:
    void begin();

    // Log methods
    void info(const char* message);
    void warn(const char* message);
    void error(const char* message);

    // Printf-style logging
    void infof(const char* format, ...);
    void warnf(const char* format, ...);
    void errorf(const char* format, ...);

    // Get logs
    uint16_t getCount();
    const LogEntry* getEntry(uint16_t index);  // 0 = oldest

    // Clear all logs
    void clear();

    // Stream JSON representation of all logs to an arbitrary Print sink.
    // Preferred over building the entire JSON in heap on ESP8266: an
    // AsyncResponseStream can be passed here directly so the response is
    // chunked out without ever holding the full payload in RAM.
    void streamJson(Print& out);

    // Exact number of bytes streamJson() writes, to size the response buffer
    size_t jsonLength();

    // Save logs to the filesystem if they changed. Warnings and errors are
    // saved at once, other entries at most once a minute. force = save now
    // (before a restart).
    void save(bool force = false);

private:
    LogEntry _entries[MAX_LOG_ENTRIES];
    uint16_t _head = 0;      // Next write position
    uint16_t _count = 0;     // Number of entries
    bool _dirty = false;     // True if logs changed since last save
    bool _urgentSave = false; // True if ERROR/WARN needs immediate save
    unsigned long _lastSave = 0;
    unsigned long _lastFailureTime = 0; // Throttles retries when the FS write keeps failing

    void addEntry(LogLevel level, const char* message);
    const char* levelToString(LogLevel level);
    void loadFromFile();
    bool saveToFile();
};

// Global instance
extern Logger logger;

#endif // LOGGER_H
