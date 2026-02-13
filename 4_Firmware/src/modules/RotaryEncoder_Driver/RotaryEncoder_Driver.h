/**
 * @file RotaryEncoder_Driver
 * @author HyTommy
 * @brief Encoder driver integrated with button, supporting Event Queue and Callbacks.
 * @version 1.0
 * @date 2025-25-10
 * @platform ESP32 / Arduino Framework
 * @dependencies
 * - ESP32Encoder (Hardware Timer Pulse Counter)
 * - OneButton (Button Debounce & Click Events)
 * - FreeRTOS (Queue Management)
**/

#ifndef ROTARY_ENCODER_DRIVER_H
#define ROTARY_ENCODER_DRIVER_H

#include <Arduino.h>
#include <functional>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>
#include <ESP32Encoder.h>
#include <OneButton.h>

enum RotaryRawEvent {
    ENC_IDLE = 0,
    ENC_CW,
    ENC_CCW,
    ENC_CLICK,
    ENC_DOUBLE_CLICK,
    ENC_LONG_PRESS
};

class RotaryEncoder_Driver {
private:
    bool _debugMode = false;
    bool _flipDir = false;
    bool _activeLow = true;
    int  _clickMs = 400;
    
    int _pinDT = -1;
    int _pinCLK = -1;
    int _pinSW = -1;

    int _stepsPerEvent = 1;
    int _stepAccumulator = 0;

    QueueHandle_t _outputQueue = NULL;
    TaskHandle_t _taskHandle = nullptr;
    ESP32Encoder* _encoderObj = nullptr;
    OneButton* _buttonObj  = nullptr;

    int64_t _lastCount = 0;
    bool _isRotatingWhilePressed = false;

    int _eventMapping[8]; 

    void trigger(RotaryRawEvent rawEvt, const char* debugLabel);
    static void taskWrapper(void* _this);
    void run(); 

public:
    RotaryEncoder_Driver();
    ~RotaryEncoder_Driver();

    void debug(bool enable);
    void setReverseDirection(bool reverse);
    void setClickInterval(int ms);
    void setStepsPerEvent(int steps);

    void setEventQueue(QueueHandle_t queue);

    void mapEvent(RotaryRawEvent rawEvt, int systemEventID);

    void init(int pin_dt, int pin_clk, int pin_sw = -1, int core = -1);

    void selfTest();

    void _handleButtonEvent(RotaryRawEvent evt);
    static void _glueClick();
    static void _glueDoubleClick();
    static void _glueLongPress();
};

#endif // ROTARY_ENCODER_DRIVER_H