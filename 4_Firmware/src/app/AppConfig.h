/**
 * @file AppConfig
 * @author HyTommy
 * @brief Config manager for Smart Dashboard
 * @version 1.0
 * @date 2025-10-25
 * @platform ESP32 / Arduino Framework
**/

#include <Arduino.h>
#include <ArduinoJson.h>
#include <FS.h>

#include "Config.h"

class AppConfig {
private:
    const char* _filename = CONFIG_DIR;
    fs::FS* _fs = nullptr;
    JsonDocument _doc;
    SemaphoreHandle_t _mutex = NULL;
    bool _debugMode = false;

    void save();

public:
    AppConfig();

    void debug(bool enable);
    void init(fs::FS* fs);
    void load();

    template <typename T>
    T get(const char* key) {
        if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(100))) {
            T value = _doc[key].as<T>();
            xSemaphoreGive(_mutex);
            return value;
        }
        return T();
    }

    JsonDocument& get() {
        return _doc;
    }

    template <typename T>
    void set(const char* key, T value) {
        if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(100))) {
            _doc[key] = value;
            save();
            xSemaphoreGive(_mutex);
        }
    }
};