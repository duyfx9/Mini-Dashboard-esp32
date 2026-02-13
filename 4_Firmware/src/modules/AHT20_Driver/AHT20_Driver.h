/**
 * @file AHT20_Driver
 * @author HyTommy
 * @brief AHT20 Sensor Driver with FreeRTOS Integration.
 * @version 1.0
 * @date 2025-10-25
 * @platform ESP32 / Arduino Framework
 * @dependencies
 * - Adafruit AHTX0 Library
 * - Wire (I2C)
**/

#ifndef AHT20_DRIVER_H
#define AHT20_DRIVER_H

#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_AHTX0.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/semphr.h>
#include <freertos/queue.h>

struct SensorData {
    float temperature;
    float humidity;
    bool isValid;
};

class AHT20_Driver {
private:
    bool _debugMode = false;
    int _pinSDA = -1;
    int _pinSCL = -1;
    uint32_t _readIntervalMs = 2000;

    Adafruit_AHTX0* _aht = nullptr;
    TaskHandle_t _taskHandle = NULL;
    SemaphoreHandle_t _dataMutex = NULL;

    float _cachedTemp = 0.0f;
    float _cachedHumi = 0.0f;
    bool _sensorReady = false;

    static void taskWrapper(void* _this);
    void run();

public:
    AHT20_Driver();
    ~AHT20_Driver();

    void debug(bool enable);
    void setReadInterval(uint32_t ms);

    void init(int pin_sda, int pin_scl, int core = -1);

    SensorData getData(); 

    void selfTest();
};

#endif // AHT20_DRIVER_H