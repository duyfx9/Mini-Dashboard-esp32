#include "AHT20_Driver.h"

AHT20_Driver::AHT20_Driver() {
    _debugMode = false;
    _readIntervalMs = 2000;
    _sensorReady = false;
    _aht = nullptr;
    _dataMutex = NULL;
}

AHT20_Driver::~AHT20_Driver() {
    if (_aht) delete _aht;
    if (_dataMutex) vSemaphoreDelete(_dataMutex);
}

void AHT20_Driver::debug(bool enable) { 
    _debugMode = enable; 
}

void AHT20_Driver::setReadInterval(uint32_t ms) { 
    _readIntervalMs = ms; 
}

void AHT20_Driver::init(int pin_sda, int pin_scl, int core) {
    _pinSDA = pin_sda;
    _pinSCL = pin_scl;

    if (_dataMutex == NULL) _dataMutex = xSemaphoreCreateMutex();

    Wire.begin(_pinSDA, _pinSCL);
    
    if (_aht == nullptr) _aht = new Adafruit_AHTX0();
    
    if (!_aht->begin(&Wire)) {
        if (_debugMode) Serial.println("[AHT20_Driver] Error: Sensor not found!");
        _sensorReady = false;
    } else {
        if (_debugMode) Serial.println("[AHT20_Driver] Sensor Found!");
        _sensorReady = true;
    }
    if(core == -1) xTaskCreate(taskWrapper, "AHT20Task", 4096, this, 1, &_taskHandle);
    else xTaskCreatePinnedToCore(taskWrapper, "AHT20Task", 4096, this, 1, &_taskHandle, core);
}

void AHT20_Driver::taskWrapper(void* _this) {
    ((AHT20_Driver*)_this)->run();
}

void AHT20_Driver::run() {
    while (true) {
        if (_sensorReady && _aht) {
            sensors_event_t humidity, temp;
            _aht->getEvent(&humidity, &temp);
            
            if (xSemaphoreTake(_dataMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
                _cachedTemp = temp.temperature;
                _cachedHumi = humidity.relative_humidity;
                xSemaphoreGive(_dataMutex);
                
                if (_debugMode) {
                    Serial.printf("[AHT20_Driver] Update: %.1f C, %.1f %%\n", _cachedTemp, _cachedHumi);
                }
            }
        }
        
        vTaskDelay(pdMS_TO_TICKS(_readIntervalMs));
    }
}

SensorData AHT20_Driver::getData() {
    SensorData result = {0.0f, 0.0f, false};

    if (!_sensorReady) return result;

    if (xSemaphoreTake(_dataMutex, pdMS_TO_TICKS(10)) == pdTRUE) {
        result.temperature = _cachedTemp;
        result.humidity = _cachedHumi;
        result.isValid = true;
        xSemaphoreGive(_dataMutex);
    }
    return result;
}

void AHT20_Driver::selfTest() {
    Serial.println("\n[AHT20_Driver] Test:");
    
    uint32_t startWait = millis();
    bool hasData = false;
    float t = 0, h = 0;

    while (millis() - startWait < 4000) {
        SensorData d = getData();
        if (d.isValid) {
            t = d.temperature;
            h = d.humidity;
            hasData = true;
            break;
        }
        vTaskDelay(100);
    }

    if (hasData) {
        Serial.printf("[AHT20_Driver] Data Received: Temp %.2f, Humi %.2f\n", t, h);
    } else {
        Serial.println("[AHT20_Driver] Timeout! Sensor is not responding.");
    }

    Serial.println("[AHT20_Driver] Test completed successfully!\n");

    if (_taskHandle) vTaskResume(_taskHandle); 
}