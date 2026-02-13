/**
 * @file MAX98357_Driver
 * @author HyTommy
 * @brief Driver for MAX98357.
 * @version 1.0
 * @date 2025-10-25
 * @platform ESP32 / Arduino Framework
 * @dependencies
 * - ESP32-audioI2S Library (Schreibfaul1)
 * - FreeRTOS
**/

#ifndef MAX98357_DRIVER_H
#define MAX98357_DRIVER_H

#include <Arduino.h>
#include <vector>
#include <functional>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>
#include <FS.h>
#include "Audio.h" // ESP32-audioI2S (Schreibfaul1)

enum AudioState {
    AUDIO_IDLE = 0,
    AUDIO_PLAYING,
    AUDIO_PAUSED,
    AUDIO_STOPPED
};

enum AudioCmdType {
    CMD_PLAY_FILE,
    CMD_TOGGLE,
    CMD_SET_VOLUME
};

struct AudioCommand {
    AudioCmdType type;
    char path[128];
    int value;
};

class MAX98357_Driver {
private:
    bool _debugMode = false;
    int _pinBCLK = -1;
    int _pinLRC = -1;
    int _pinDOUT = -1;
    int _defaultVol = 21; 

    Audio* _audio = nullptr;
    fs::FS* _fs = nullptr;
    QueueHandle_t _cmdQueue = NULL;
    TaskHandle_t _taskHandle = NULL;
    
    volatile bool _isInitialized = false;
    volatile AudioState _currentState = AUDIO_STOPPED;

    std::function<void()> _cbOnFinish = nullptr;
    std::function<void(const char*)> _cbOnError = nullptr;

    static void taskWrapper(void* _this);
    void run();
    void sendCommand(AudioCommand cmd);

public:
    MAX98357_Driver();
    ~MAX98357_Driver();

    void debug(bool enable);
    void setInitialVolume(uint8_t vol);
    void onFinish(std::function<void()> cb);
    void onError(std::function<void(const char*)> cb);

    void init(int pin_bclk, int pin_lrc, int pin_dout, fs::FS* fs = nullptr, int core = -1);

    void selfTest();

    void play(const char* filepath);
    void toggle();
    void stop();
    void setVolume(uint8_t vol);

    bool isPlaying();
    uint32_t getCurrentTime();
    uint32_t getTotalDuration();
    uint8_t getVolume();

    void _handleEOF();
    void _handleInfo(const char* info);
};

#endif // MAX98357_DRIVER_H