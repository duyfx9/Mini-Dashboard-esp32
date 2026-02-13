/**
 * @file Screens
 * @author HyTommy
 * @brief Screens, items for Smart Dashboard
 * @version 1.0
 * @date 2025-10-25
 * @platform ESP32 / Arduino Framework
**/

#include <TFT_eSPI.h>
#include <TJpg_Decoder.h>
#include <vector>
#include "Assets.h"
#include "Config.h"

struct PhotoItem {
    String name;
    uint8_t* data = nullptr; 
    size_t size = 0;         
};

void drawThemeBitmap(TFT_eSPI* tft, int x, int y, int w, int h, const uint16_t* bitmap, int32_t transparent = -1);

// SCR_BOOT
class ScreenBoot {
private:
    int SQ_SIZE = 22;
    int GAP = 4;
    int FINAL_GAP = 20;
    int boot_phase = 0;
    float fly_progress = 0.0;
    int boot_angle = 0;
    int boot_timer = 0;
    int cx = 160, cy = 120;
    int text_brightness = 0;
    
    struct RectPos { int x; int y; };
    RectPos prev_pos[4];

    int lerp(int start, int end, float t);

public:
    bool isFinished = false;

    void init();
    void draw(TFT_eSPI* tft);
};

// SCR_HOME
enum HomeFocusItem {
    FOCUS_NONE = -1,
    FOCUS_VOL = 0,
    FOCUS_PREV,
    FOCUS_PLAY,
    FOCUS_NEXT,
    FOCUS_SHUFFLE,
    FOCUS_MAX
};

class ScreenHome {
private:
    TFT_eSprite* _sprPhoto = nullptr;

    const int PHOTO_FRAME_X = 165;
    const int PHOTO_FRAME_Y = 26;
    const int PHOTO_FRAME_W = 150;
    const int PHOTO_FRAME_H = 123;

    float _t = 0.0, _h = 0.0;
    float _prevT = -99; 
    float _prevH = -99;
    String _time = "00:00";
    String _day = "DAY";
    String _date = "00/00/0000";
    bool _wifi = false;

    std::vector<PhotoItem>* _photoCache = nullptr;
    uint16_t* _pBufNow = nullptr;
    uint16_t* _pBufNext = nullptr;
    
    uint32_t _photoTimer = 0;
    int _photoIdx = -1;
    bool _isFirstLoad = true;

    bool _isFading = false;
    int _fadeAlpha = 0;
    bool _needRedraw = false;

    String _songTitle = "";
    int _vol = 15;
    bool _isPlaying = false;
    bool _lastPlayState = false;
    bool _isShuffle = false;
    String _currentPlaybackTime = "0:00";

    HomeFocusItem _focusItem = FOCUS_PLAY;
    HomeFocusItem _lastFocusItem = FOCUS_NONE;
    bool _isEditing = false;
    bool _lastEditingState = false;

    void drawFocus(TFT_eSPI* tft, HomeFocusItem item, bool active, bool editMode);
    void decodeImage(int index, uint16_t* buffer);
public:
    void init(TFT_eSPI* tft);
    
    void setSensor(float t, float h);
    void setMusic(String title, bool playing, int vol, bool shuffle, String time);
    void setSystem(String time, String day, String date, bool wifi);
    void setPhotoList(std::vector<PhotoItem>* cache);
    
    void moveFocus(int direction);
    void toggleEdit();
    HomeFocusItem getFocusItem();
    bool isEditing();

    bool isAnimating();
    void draw(TFT_eSPI* tft);
    void drawPhotoWidget(TFT_eSPI* tft);
};

// SCR_SETTINGS
enum SettingsFocusItem {
    FOCUS_SET_NONE = -1,
    FOCUS_SET_WEBSERVER,
    FOCUS_SET_HOME,
    FOCUS_SET_RESTART,
    FOCUS_SET_MAX
};

class ScreenSettings {
private:

    SettingsFocusItem _focusItem = FOCUS_SET_HOME;
    SettingsFocusItem _lastFocusItem = FOCUS_SET_NONE;

    void drawFocus(TFT_eSPI* tft, SettingsFocusItem item, bool active);

public:
    void init(TFT_eSPI* tft);
    void moveFocus(int direction);
    SettingsFocusItem getFocusItem();
    void draw(TFT_eSPI* tft);
};

// SCR_WEBSERVER
enum WebServerFocusItem {
    FOCUS_WS_CANCEL = 0, 

    FOCUS_WS_DISABLE,
    FOCUS_WS_CHANGE_WIFI,
    
    FOCUS_WS_MAX
};

class ScreenWebserver {
private:

    bool _isConnected = false; 
    
    String _apSSID = "";
    String _apPass = "";
    String _localIP = "";
    String _logs[4];

    WebServerFocusItem _focusItem = FOCUS_WS_CANCEL; 
    WebServerFocusItem _lastFocusItem = FOCUS_WS_MAX;

    void drawFocus(TFT_eSPI* tft, WebServerFocusItem item, bool active);

public:
    void init(TFT_eSPI* tft);
    
    void setAPInfo(String ssid, String pass);
    void setLocalIP(String ip);
    void setConnectionState(bool connected);
    void pushLog(String msg);

    void moveFocus(int direction);
    WebServerFocusItem getFocusItem();

    void draw(TFT_eSPI* tft);
};

extern ScreenBoot SCR_Boot;
extern ScreenHome SCR_Home;
extern ScreenSettings SCR_Settings;
extern ScreenWebserver SCR_Webserver;