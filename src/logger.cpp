#include "logger.h"
#include "config.h"
#include <time.h>
#include <stdarg.h>
#include "filesystem.h"
#include "state_lock.h"

Logger logger;

// Log retention: 7 days in seconds
#define LOG_RETENTION_SECONDS (7 * 24 * 60 * 60)

// Save interval: 60 seconds (reduce flash wear)
#define LOG_SAVE_INTERVAL_MS 60000

// File header for version checking
struct LogFileHeader {
    uint32_t magic;      // 0x4C4F4731 = "LOG1"
    uint16_t count;      // Number of entries
    uint16_t head;       // Head position
};
#define LOG_FILE_MAGIC 0x4C4F4731

// Logs are written to a temporary file first and then renamed, so a power
// loss during a save never leaves a truncated log file behind
#define LOG_TMP_PATH "/logs.tmp"

void Logger::begin() {
    _head = 0;
    _count = 0;
    _dirty = false;
    _lastSave = 0;

    // Mount the filesystem (formats a damaged partition instead of failing)
    if (fsBegin()) {
        loadFromFile();
    } else {
        Serial.println("[LOGGER] No filesystem, logs are kept in RAM only");
    }

    info("Logger initialized");
    if (fsResetReason() != nullptr) {
        warn(fsResetReason());
    }
}

void Logger::loadFromFile() {
    const char* path = LOG_FILE_PATH;
    if (!FILESYSTEM.exists(path)) {
        // Power loss between removing the old file and renaming the new one
        path = LOG_TMP_PATH;
        if (!FILESYSTEM.exists(path)) {
            Serial.println("[LOGGER] No log file found, starting fresh");
            return;
        }
    }

    File file = FILESYSTEM.open(path, "r");
    if (!file) {
        Serial.println("[LOGGER] Log file unreadable, starting fresh");
        return;
    }

    // Read header
    LogFileHeader header;
    if (file.read((uint8_t*)&header, sizeof(header)) != sizeof(header)) {
        Serial.println("[LOGGER] Invalid log file header");
        file.close();
        return;
    }

    // Verify magic
    if (header.magic != LOG_FILE_MAGIC) {
        Serial.println("[LOGGER] Log file magic mismatch, starting fresh");
        file.close();
        return;
    }

    // Read entries
    uint16_t validCount = min(header.count, (uint16_t)MAX_LOG_ENTRIES);
    uint16_t loaded = 0;

    for (uint16_t i = 0; i < validCount; i++) {
        LogEntry entry;
        if (file.read((uint8_t*)&entry, sizeof(entry)) != sizeof(entry)) {
            break;
        }

        // The file may be damaged: never trust its strings or enum values
        entry.message[sizeof(entry.message) - 1] = '\0';
        if ((int)entry.level < (int)LogLevel::INFO || (int)entry.level > (int)LogLevel::ERROR) {
            continue;
        }

        // Check retention - skip entries older than 7 days
        time_t now = time(nullptr);
        if (now > 1000000000 && entry.epochTime > 0) {
            if ((now - entry.epochTime) > LOG_RETENTION_SECONDS) {
                continue;  // Skip old entry
            }
        }

        _entries[loaded] = entry;
        loaded++;
    }

    file.close();

    _count = loaded;
    _head = loaded % MAX_LOG_ENTRIES;

    Serial.printf("[LOGGER] Loaded %d logs from file\n", loaded);
}

bool Logger::saveToFile() {
    if (!fsMounted()) {
        return false;
    }

    File file = FILESYSTEM.open(LOG_TMP_PATH, "w");
    if (!file) {
        Serial.println("[LOGGER] Failed to open log file for writing");
        return false;
    }

    // Write header
    LogFileHeader header;
    header.magic = LOG_FILE_MAGIC;
    header.count = _count;
    header.head = _head;
    size_t expected = sizeof(header) + (size_t)_count * sizeof(LogEntry);
    size_t written = file.write((uint8_t*)&header, sizeof(header));

    // Write entries in order (oldest first)
    for (uint16_t i = 0; i < _count; i++) {
        const LogEntry* entry = getEntry(i);
        if (entry) {
            written += file.write((uint8_t*)entry, sizeof(LogEntry));
        }
    }

    file.close();

    if (written != expected) {
        Serial.println("[LOGGER] Log file write incomplete (filesystem full?)");
        FILESYSTEM.remove(LOG_TMP_PATH);
        return false;
    }

    // SPIFFS can't rename onto an existing file
    FILESYSTEM.remove(LOG_FILE_PATH);
    if (!FILESYSTEM.rename(LOG_TMP_PATH, LOG_FILE_PATH)) {
        Serial.println("[LOGGER] Failed to rename log file");
        return false;
    }
    _dirty = false;
    _lastSave = millis();

    Serial.printf("[LOGGER] Saved %d logs to file\n", _count);
    return true;
}

void Logger::save(bool force) {
    if (!_dirty) return;
    if (force) {
        saveToFile();
        return;
    }

    unsigned long now = millis();
    bool dueByUrgent = _urgentSave;
    bool dueByTime = (now - _lastSave) >= LOG_SAVE_INTERVAL_MS;
    if (!dueByUrgent && !dueByTime) return;

    // If the previous attempt failed, back off for a full save interval before
    // hammering the filesystem again. Without this an urgent flag combined with
    // a stuck FS would call saveToFile() on every loop iteration.
    if (_lastFailureTime != 0 && (now - _lastFailureTime) < LOG_SAVE_INTERVAL_MS) {
        return;
    }

    if (saveToFile()) {
        _urgentSave = false;
        _lastFailureTime = 0;
    } else {
        _lastFailureTime = now;
    }
}

void Logger::info(const char* message) {
    addEntry(LogLevel::INFO, message);
}

void Logger::warn(const char* message) {
    addEntry(LogLevel::WARN, message);
}

void Logger::error(const char* message) {
    addEntry(LogLevel::ERROR, message);
}

void Logger::infof(const char* format, ...) {
    char buffer[LOG_MESSAGE_SIZE];
    va_list args;
    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    info(buffer);
}

void Logger::warnf(const char* format, ...) {
    char buffer[LOG_MESSAGE_SIZE];
    va_list args;
    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    warn(buffer);
}

void Logger::errorf(const char* format, ...) {
    char buffer[LOG_MESSAGE_SIZE];
    va_list args;
    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    error(buffer);
}

void Logger::addEntry(LogLevel level, const char* message) {
    // The update checker logs without holding the lock, while a web request
    // may be reading or adding entries (ESP32; recursive, so nesting is fine)
    StateLock lock;
    LogEntry& entry = _entries[_head];

    entry.uptimeMs = millis();
    entry.level = level;

    // Get epoch time if NTP is synced
    time_t now = time(nullptr);
    entry.epochTime = (now > 1000000000) ? now : 0;

    // Copy message, truncate if needed
    strncpy(entry.message, message, sizeof(entry.message) - 1);
    entry.message[sizeof(entry.message) - 1] = '\0';

    // Also print to Serial for debugging
    Serial.printf("[LOG][%s] %s\n", levelToString(level), message);

    // Advance head (circular buffer)
    _head = (_head + 1) % MAX_LOG_ENTRIES;
    if (_count < MAX_LOG_ENTRIES) {
        _count++;
    }

    _dirty = true;

    // Mark for urgent save on important events (but don't block here)
    // The main loop will call save() which checks _urgentSave
    if (level == LogLevel::ERROR || level == LogLevel::WARN) {
        _urgentSave = true;
    }
}

uint16_t Logger::getCount() {
    return _count;
}

const LogEntry* Logger::getEntry(uint16_t index) {
    if (index >= _count) return nullptr;

    // Calculate actual position in circular buffer
    // If buffer is full, oldest entry is at _head
    // If buffer is not full, oldest entry is at 0
    uint16_t pos;
    if (_count < MAX_LOG_ENTRIES) {
        pos = index;
    } else {
        pos = (_head + index) % MAX_LOG_ENTRIES;
    }

    return &_entries[pos];
}

void Logger::clear() {
    _head = 0;
    _count = 0;
    _dirty = false;

    // Delete log file
    if (fsMounted()) {
        FILESYSTEM.remove(LOG_FILE_PATH);
        FILESYSTEM.remove(LOG_TMP_PATH);
    }

    info("Log cleared");
}

const char* Logger::levelToString(LogLevel level) {
    switch (level) {
        case LogLevel::INFO:  return "INFO";
        case LogLevel::WARN:  return "WARN";
        case LogLevel::ERROR: return "ERROR";
        default: return "???";
    }
}

// Counts what is printed to it and drops the data
class CountingPrint : public Print {
public:
    size_t count = 0;
    size_t write(uint8_t) override { count++; return 1; }
    size_t write(const uint8_t*, size_t size) override { count += size; return size; }
};

size_t Logger::jsonLength() {
    CountingPrint counter;
    streamJson(counter);
    return counter.count;
}

void Logger::streamJson(Print& out) {
    out.print('[');

    for (uint16_t i = 0; i < _count; i++) {
        const LogEntry* entry = getEntry(i);
        if (!entry) continue;

        if (i > 0) out.print(',');

        // printf-style write avoids the temporary String allocations the old
        // toJson() did per entry. AsyncResponseStream chunks this out as it goes.
        out.printf("{\"u\":%lu,\"e\":%lu,\"l\":\"%s\",\"m\":\"",
                   entry->uptimeMs,
                   (unsigned long)entry->epochTime,
                   levelToString(entry->level));

        // Escape quotes, backslashes and newlines in the message. Other control
        // characters (e.g. from an SSID) are not allowed in JSON: drop them.
        for (const char* p = entry->message; *p; p++) {
            char c = *p;
            if (c == '"')       out.print("\\\"");
            else if (c == '\\') out.print("\\\\");
            else if (c == '\n') out.print("\\n");
            else if (c == '\r') out.print("\\r");
            else if ((unsigned char)c >= 0x20) out.write(c);
        }

        out.print("\"}");
    }

    out.print(']');
}
