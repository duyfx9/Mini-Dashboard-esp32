/**
 * @file SysCtrl
 * @author HyTommy
 * @brief Central System Controller for Smart Dashboard
 * @version 1.0
 * @date 2025-10-25
 * @platform ESP32 / Arduino Framework
**/

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>
#include <vector>
#include "time.h"

#include "Config.h"

#include "../modules/TFT_Driver/TFT_Driver.h"
#include "../modules/RotaryEncoder_Driver/RotaryEncoder_Driver.h"
#include "../modules/MAX98357_Driver/MAX98357_Driver.h"
#include "../modules/AHT20_Driver/AHT20_Driver.h"
#include "../modules/SD_MMC_Driver/SD_MMC_Driver.h"

#include "Screens.h"
#include "AppConfig.h"
#include "AppWiFi.h"

enum SystemEventID {
    EVT_NONE = 0,

    INPUT_ENC_CW,
    INPUT_ENC_CCW,
    INPUT_ENC_CLICK,
    INPUT_ENC_DOUBLE_CLICK,
    INPUT_ENC_LONG_PRESS,

    EVT_AUDIO_EOF,
    EVT_SYSTEM_REBOOT,
    EVT_SAVE_WIFI_CONFIG,
    EVT_WEBSERVER_LOG,
    EVT_SAVE_SETTINGS,
    EVT_RESET_SETTINGS,

    EVT_SCR_BOOT,
    EVT_SCR_HOME,
    EVT_SCR_SETTINGS,
    EVT_SCR_WEBSERVER
};

enum ScreenState {
    SCR_BOOT,
    SCR_HOME,
    SCR_SETTINGS,
    SCR_WEBSERVER
};

class SysCtrl {
private:
    QueueHandle_t _inputQueue; 
    QueueHandle_t _eventQueue;
    QueueSetHandle_t _queueSet; 
    TaskHandle_t _taskHandle = NULL;

    TFT_Driver* _tft;
    RotaryEncoder_Driver* _rotary;
    MAX98357_Driver* _audio;
    AHT20_Driver* _sensor;
    SD_MMC_Driver* _sd;

    AppConfig _config;

    uint32_t _lastTimeUpdate = 0;
    const long _gmtOffset_sec = 7 * 3600;
    const int  _daylightOffset_sec = 0;

    ScreenState _currentScreen = SCR_BOOT;
    int _cursorIndex = 0;
    bool _isEditing = false;

    bool _isDirty = true;           
    uint32_t _lastRenderTime = 0;

    uint8_t* _photoPoolPtr = nullptr;
    size_t   _maxPhotoSlotSize = 0;
    std::vector<String> _musicPlaylist;
    std::vector<PhotoItem> _photoCache;
    
    int _currentVol = 0;
    int _currentSongIndex = 0;
    bool _isShuffle = false;
    int _playbackSeconds = 0;
    uint32_t _lastOneSecond = 0;

    static void taskWrapper(void* _this);
    void run(); 

    void handleInput(SystemEventID evt);
    void logicHome(SystemEventID evt);
    void logicSettings(SystemEventID evt);
    void logicWebserver(SystemEventID evt);

    void updateDisplay();

    void scanMusicFolder();
    void loadPhotosToPSRAM();
    bool hasExtension(String fileName, String ext);
    String formatTime(int s);
    void updateSystemTime();
    void reloadAssets();
    void playCurrent();
    void playNext();
    void playPrev();
    void toggleShuffle();
    void togglePlay();
    void stop();

public:
    SysCtrl();

    void init();
    void requestRender();
};