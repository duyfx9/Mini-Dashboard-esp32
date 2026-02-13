#include "AppConfig.h"

AppConfig::AppConfig() {
    _mutex = xSemaphoreCreateMutex();
}

void AppConfig::debug(bool enable) {
    _debugMode = enable;
}

void AppConfig::init(fs::FS* fs) {
    _fs = fs;
    load();
}

void AppConfig::load() {
    if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(1000))) {
        bool needCreateDefault = false;

        if (!_fs->exists(_filename)) {
            if (_debugMode) Serial.println("[AppConfig] File not found. Creating defaults...");
            needCreateDefault = true;
        } else {
            File file = _fs->open(_filename, "r");
            if (file) {
                DeserializationError error = deserializeJson(_doc, file);
                if (error) {
                    if (_debugMode) Serial.println("[AppConfig] JSON corrupted! Resetting...");
                    needCreateDefault = true;
                }
                file.close();
            } else {
                needCreateDefault = true;
            }
        }

        if (needCreateDefault) {
            _doc.clear();
            _doc["wifi_ssid"] = "";
            _doc["wifi_pass"] = "";
            _doc["interval"] = DefConfig.photoInterval;
            _doc["vol"] = DefConfig.defaultVol;
            _doc["col_pri"] = DefConfig.colorPrimary;
            _doc["col_txt"] = DefConfig.colorText;
            _doc["col_bg"] = DefConfig.colorBg;
            _doc["rotSteps"] = DefConfig.rotStepsPerEvent;

            if (_debugMode) Serial.println("[AppConfig] Default config loaded successfully.");
            save();
        } else {
            if (_debugMode) Serial.println("[AppConfig] Loaded successfully.");
        }

        xSemaphoreGive(_mutex);
    }
}

void AppConfig::save() {
    if (!_fs) return;

    File file = _fs->open(_filename, "w");
    if (file) {
        serializeJson(_doc, file);
        file.close();
    } else {
        if (_debugMode) Serial.println("[AppConfig] Failed to write file!");
    }
    if (_debugMode) Serial.println("[AppConfig] Saved successfully.");
}