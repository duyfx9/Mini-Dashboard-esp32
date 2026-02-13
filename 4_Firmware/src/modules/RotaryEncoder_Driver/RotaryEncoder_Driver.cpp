#include "RotaryEncoder_Driver.h"

static RotaryEncoder_Driver* __instance = nullptr;

void RotaryEncoder_Driver::_glueClick()       { if(__instance) __instance->_handleButtonEvent(ENC_CLICK); }
void RotaryEncoder_Driver::_glueDoubleClick() { if(__instance) __instance->_handleButtonEvent(ENC_DOUBLE_CLICK); }
void RotaryEncoder_Driver::_glueLongPress()   { if(__instance) __instance->_handleButtonEvent(ENC_LONG_PRESS); }

RotaryEncoder_Driver::RotaryEncoder_Driver() {
    _debugMode = false;
    _activeLow = true;
    _flipDir = false;
    _clickMs = 400;
    _outputQueue = NULL;
    
    for(int i=0; i<8; i++) _eventMapping[i] = -1;
}

RotaryEncoder_Driver::~RotaryEncoder_Driver() {
    if (_encoderObj) delete _encoderObj;
    if (_buttonObj) delete _buttonObj;
}

void RotaryEncoder_Driver::debug(bool enable) { _debugMode = enable; }
void RotaryEncoder_Driver::setReverseDirection(bool reverse) { _flipDir = reverse; }
void RotaryEncoder_Driver::setClickInterval(int ms) { 
    _clickMs = ms;
    if (_buttonObj) _buttonObj->setClickMs(_clickMs);
}
void RotaryEncoder_Driver::setStepsPerEvent(int steps) {
    if (steps < 1) steps = 1;
    _stepsPerEvent = steps;
    _stepAccumulator = 0;
}

void RotaryEncoder_Driver::setEventQueue(QueueHandle_t queue) {
    _outputQueue = queue;
}

void RotaryEncoder_Driver::mapEvent(RotaryRawEvent rawEvt, int systemEventID) {
    if (rawEvt >= 0 && rawEvt < 8) {
        _eventMapping[rawEvt] = systemEventID;
        if(_debugMode) Serial.printf("[RotaryEncoder_Driver] Mapped RAW %d -> SYS %d\n", rawEvt, systemEventID);
    }
}

void RotaryEncoder_Driver::init(int pin_dt, int pin_clk, int pin_sw, int core) {
    _pinDT = pin_dt;
    _pinCLK = pin_clk;
    _pinSW = pin_sw;
    __instance = this;

    _encoderObj = new ESP32Encoder();
    ESP32Encoder::useInternalWeakPullResistors = puType::up;
    _encoderObj->attachHalfQuad(_pinDT, _pinCLK);
    _encoderObj->setCount(0);
    _lastCount = 0;

    if (_pinSW != -1) {
        _buttonObj = new OneButton(_pinSW, _activeLow);
        _buttonObj->setClickMs(_clickMs);
        
        _buttonObj->attachClick(_glueClick);
        _buttonObj->attachDoubleClick(_glueDoubleClick);
        _buttonObj->attachLongPressStart(_glueLongPress);
    }

    if(_debugMode) Serial.printf("[RotaryEncoder_Driver] Init DT:%d CLK:%d SW:%d\n", _pinDT, _pinCLK, _pinSW);

    if(core == -1 ) xTaskCreate(taskWrapper, "RotaryTask", 3072, this, 2, &_taskHandle);
    else xTaskCreatePinnedToCore(taskWrapper, "RotaryTask", 3072, this, 2, &_taskHandle, core);
}

void RotaryEncoder_Driver::taskWrapper(void* _this) {
    ((RotaryEncoder_Driver*)_this)->run();
}

void RotaryEncoder_Driver::run() {
    if (!_encoderObj) return;

    while (true) {
        bool isPressed = false;
        if (_buttonObj) {
            _buttonObj->tick();
            isPressed = _buttonObj->isLongPressed();
        }

        int64_t newCount = _encoderObj->getCount() / 2;
        int64_t diff = newCount - _lastCount;

        if (diff != 0) {
            _lastCount = newCount;

            if (_buttonObj && _buttonObj->isLongPressed()) {
                _isRotatingWhilePressed = true;
                return; 
            }

            _stepAccumulator += diff;
            if (abs(_stepAccumulator) >= _stepsPerEvent) {
                
                bool cw = (_stepAccumulator < 0);
                if (_flipDir) cw = !cw;

                trigger(cw ? ENC_CW : ENC_CCW, cw ? "CW" : "CCW");
                _stepAccumulator = 0;
            }
        }

        vTaskDelay(pdMS_TO_TICKS(5));
    }
}

void RotaryEncoder_Driver::_handleButtonEvent(RotaryRawEvent evt) {
    const char* label = "";
    switch(evt) {
        case ENC_CLICK: label = "CLICK"; break;
        case ENC_DOUBLE_CLICK: label = "DOUBLE_CLICK"; break;
        case ENC_LONG_PRESS: label = "LONG_PRESS"; break;
        default: break;
    }
    trigger(evt, label);
}

void RotaryEncoder_Driver::trigger(RotaryRawEvent rawEvt, const char* debugLabel) {
    
    int mappedID = -1;
    if (rawEvt >= 0 && rawEvt < 8) {
        mappedID = _eventMapping[rawEvt];
    }

    if (_debugMode) {
        if (mappedID != -1) {
            Serial.printf("[RotaryEncoder_Driver] %s -> Sending ID: %d\n", debugLabel, mappedID);
        } else {
            Serial.printf("[RotaryEncoder_Driver] %s (Ignored - No Map)\n", debugLabel);
        }
    }

    if (_outputQueue != NULL && mappedID != -1) {
        xQueueSend(_outputQueue, &mappedID, 0); 
    }
}

// --- SELF TEST ---
void RotaryEncoder_Driver::selfTest() {
    Serial.println("\n[RotaryEncoder_Driver] Test:");
    Serial.println("[RotaryEncoder_Driver] Please: Rotate CW -> Rotate CCW -> Click -> Double Click -> Long Press");

    mapEvent(ENC_CW, 1001);
    mapEvent(ENC_CCW, 1002);
    mapEvent(ENC_CLICK, 1003);
    mapEvent(ENC_DOUBLE_CLICK, 1004);
    mapEvent(ENC_LONG_PRESS, 1005);
    bool localQueue = false;
    if (_outputQueue == NULL) {
        _outputQueue = xQueueCreate(10, sizeof(int));
        localQueue = true;
    }

    int step = 0;
    int receivedID;
    
    uint32_t start = millis();
    while (millis() - start < 15000 && step < 5) {
        if (xQueueReceive(_outputQueue, &receivedID, pdMS_TO_TICKS(100))) {
            if (step == 0 && receivedID == 1001) {
                Serial.println("  [RotaryEncoder_Driver] CW Detected");
                step++;
            } else if (step == 1 && receivedID == 1002) {
                Serial.println("  [RotaryEncoder_Driver] CCW Detected");
                step++;
            } else if (step == 2 && receivedID == 1003) {
                Serial.println("  [RotaryEncoder_Driver] Click Detected");
                step++;
            } else if (step == 3 && receivedID == 1004) {
                Serial.println("  [RotaryEncoder_Driver] Double Click Detected");
                step++;
            } else if (step == 4 && receivedID == 1005) {
                Serial.println("  [RotaryEncoder_Driver] Long Press Detected");
                step++;
            } else {
                Serial.printf("  [Ignored] Got ID %d, waiting for step %d\n", receivedID, step);
            }
        }
    }

    if (step == 5) Serial.println("[RotaryEncoder_Driver] Test completed successfully!");

    mapEvent(ENC_CW, -1);
    mapEvent(ENC_CCW, -1);
    mapEvent(ENC_CLICK, -1);
    mapEvent(ENC_DOUBLE_CLICK, -1);
    mapEvent(ENC_LONG_PRESS, -1);

    if (localQueue) {
        vQueueDelete(_outputQueue);
        _outputQueue = NULL;
    }
}