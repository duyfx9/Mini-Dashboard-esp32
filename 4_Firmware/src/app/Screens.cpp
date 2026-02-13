#include "Screens.h"

ScreenBoot SCR_Boot;
ScreenHome SCR_Home;
ScreenSettings SCR_Settings;
ScreenWebserver SCR_Webserver;

uint16_t global_color_primary = 0xFC00;
uint16_t global_color_text    = 0xFFFF;
uint16_t global_color_bg      = 0x0000;
int      global_photo_interval = 8000;

static uint16_t* _decodePtr = nullptr;
static int _decodeW = 150;

bool tft_output(int16_t x, int16_t y, uint16_t w, uint16_t h, uint16_t* bitmap) {
    if (_decodePtr == nullptr) return false;
    
    for (int16_t j = 0; j < h; j++) {
        for (int16_t i = 0; i < w; i++) {
            int pos = (y + j) * _decodeW + (x + i);
            _decodePtr[pos] = bitmap[j * w + i];
        }
    }
    return true;
}

void drawThemeBitmap(TFT_eSPI* tft, int x, int y, int w, int h, const uint16_t* bitmap, int32_t transparent) {
    uint16_t lineBuffer[w];
    uint16_t transparentMask = 0x0020;

    for (int row = 0; row < h; row++) {
        memcpy_P(lineBuffer, bitmap + (row * w), w * 2);

        for (int col = 0; col < w; col++) {
            uint16_t pixel = lineBuffer[col];


            if (pixel == (uint16_t)transparent && transparent != -1){
                lineBuffer[col] = transparentMask;
            }
            else if (pixel == ASSET_COLOR_PRIMARY) {
                lineBuffer[col] = SysConfig.colorPrimary;
            } 
            else if (pixel == ASSET_COLOR_TEXT) {
                lineBuffer[col] = SysConfig.colorText;
            }
            else if (pixel == ASSET_COLOR_BG) {
                lineBuffer[col] = SysConfig.colorBg;
            }
        }

        if(transparent != -1) tft->pushImage(x, y + row, w, 1, lineBuffer, transparentMask);
        else tft->pushImage(x, y + row, w, 1, lineBuffer);
    }
}

// SCR_BOOT
int ScreenBoot::lerp(int start, int end, float t) {
    return start + (int)((end - start) * t);
}

void ScreenBoot::init() {
    for(int i=0; i<4; i++) { prev_pos[i].x = -200; prev_pos[i].y = -200; }
}

void ScreenBoot::draw(TFT_eSPI* _tft) {
    if (boot_phase == 0) {
        for(int i=0; i<4; i++) {
            _tft->fillRect(prev_pos[i].x, prev_pos[i].y, SQ_SIZE, SQ_SIZE, TFT_BLACK);
        }

        int target_x[4] = { cx - SQ_SIZE - GAP/2,  cx + GAP/2,             cx - SQ_SIZE - GAP/2,  cx + GAP/2 };
        int target_y[4] = { cy - SQ_SIZE - GAP/2 - 20, cy - SQ_SIZE - GAP/2 - 20, cy + GAP/2 - 20,       cy + GAP/2 - 20 };
        
        int start_x[4] = { target_x[0],   _tft->width(),   -SQ_SIZE,      target_x[3] };
        int start_y[4] = { -SQ_SIZE,      target_y[1],   target_y[2],   _tft->height() };

        float ease = 1.005 - pow(1.0 - fly_progress, 2); 

        for(int i=0; i<4; i++) {
            int curr_x = lerp(start_x[i], target_x[i], ease);
            int curr_y = lerp(start_y[i], target_y[i], ease);

            _tft->fillRect(curr_x, curr_y, SQ_SIZE, SQ_SIZE, 0x03EF);
            
            prev_pos[i].x = curr_x;
            prev_pos[i].y = curr_y;
        }
        
        fly_progress += BOOT_ANIM_SPEED;
        if (fly_progress >= 1.0) boot_phase = 1;
    }
    else if (boot_phase == 1) {
        if (text_brightness < 255) {
            text_brightness += BOOT_TEXT_SPEED;
            if (text_brightness > 255) text_brightness = 255;

            uint16_t fadeColor = _tft->color565(text_brightness, text_brightness, text_brightness);
        
            _tft->setTextDatum(TC_DATUM);
            _tft->setTextColor(fadeColor, TFT_BLACK);
            _tft->setFreeFont(NULL);
            _tft->drawString("Starting System...", cx, cy + 40);
        }
        else {
            int spinner_y = cy + 80; 
            int radius = 12;

            float old_rad = (boot_angle - 4) * 0.0174532925;
            _tft->fillCircle(cx + (int)(cos(old_rad)*radius), spinner_y + (int)(sin(old_rad)*radius), 3, TFT_BLACK);

            for(int i = 0; i < 1 + (boot_timer/2 < 29 ? boot_timer/2 : 34); i++){
                float rad = (boot_angle + (4*i)) * 0.0174532925;
                int new_x = cx + (int)(cos(rad) * radius);
                int new_y = spinner_y + (int)(sin(rad) * radius);
                _tft->fillCircle(new_x, new_y, 2, TFT_WHITE);
            }

            boot_angle += 4;
            if (boot_angle >= 360) boot_angle = 0;

            boot_timer++;
            if (boot_timer > 100) isFinished = true;
        }
    }
}

// SCR_HOME
void ScreenHome::drawFocus(TFT_eSPI* tft, HomeFocusItem item, bool active, bool editMode) {
    tft->setTextSize(1);
    tft->setFreeFont(&FreeSansBold9pt7b);
    tft->setTextColor(SysConfig.colorText, SysConfig.colorBg);

    switch(item) {
        case FOCUS_VOL:
            tft->fillRect(25, 203, 37, 21, SysConfig.colorBg);
            if (active) {
                if (editMode) drawThemeBitmap(tft, 25, 203, 37, 21, image_Vol_Modify_pixels);
                else          drawThemeBitmap(tft, 25, 203, 37, 21, image_Vol_Selected_pixels);
            }
            tft->setTextDatum(TL_DATUM);
            tft->setFreeFont(&FreeSansBold9pt7b);
            tft->drawString(String(_vol), 33, 206);

            break;
            
        case FOCUS_PREV:
            tft->fillRect(79, 203, 45, 21, SysConfig.colorBg);
            if (active) drawThemeBitmap(tft, 79, 203, 45, 21, image_Prev_Selected_pixels);
            tft->setTextDatum(TL_DATUM);
            tft->drawString("Prev", 82, 205);

            break;

        case FOCUS_PLAY:
            tft->fillRect(130, 203, 60, 25, SysConfig.colorBg);
            if (active) {
                if (_isPlaying) drawThemeBitmap(tft, 136, 203, 48, 25, image_Stop_Selected_pixels); 
                else            drawThemeBitmap(tft, 138, 203, 44, 25, image_Play_Selected_pixels);
            }
            tft->setTextDatum(TL_DATUM);
            if (_isPlaying) tft->drawString("Stop", 139, 206);
            else            tft->drawString("Play", 141, 206);

            break;

        case FOCUS_NEXT:
            tft->fillRect(195, 203, 47, 21, SysConfig.colorBg);
            if (active) drawThemeBitmap(tft, 195, 203, 47, 21, image_Next_Selected_pixels);
            tft->setTextDatum(TL_DATUM);
            tft->drawString("Next", 198, 205);

            break;

        case FOCUS_SHUFFLE:
            tft->fillRect(258, 203, 38, 21, SysConfig.colorBg);
            if (active) {
                drawThemeBitmap(tft, 258, 203, 38, 21, image_Shuffle_Selected_pixels);
            }
            if (_isShuffle) drawThemeBitmap(tft, 262, 208, 30, 13, image_Shuffle_on_pixels);
            else            drawThemeBitmap(tft, 262, 208, 30, 13, image_Shuffle_off_pixels);

            break;
        default: break;
    }
}

bool ScreenHome::isAnimating() {
    return _isFading;
}

void SCR_Home_InitSprite(TFT_eSPI* tft, TFT_eSprite** spr) {
    if (*spr == nullptr) {
        *spr = new TFT_eSprite(tft);
        (*spr)->setColorDepth(16);
        (*spr)->createSprite(140, 109);
    }
}

void ScreenHome::setPhotoList(std::vector<PhotoItem>* cache) {
    _photoCache = cache;
}

void ScreenHome::decodeImage(int index, uint16_t* buffer) {
    if (!_photoCache || _photoCache->empty()) return;
    if (index < 0 || index >= _photoCache->size()) return;

    _decodePtr = buffer;
    
    uint8_t* jpgData = (*_photoCache)[index].data;
    size_t jpgSize = (*_photoCache)[index].size;

    TJpgDec.drawJpg(0, 0, jpgData, jpgSize);
    
    _decodePtr = nullptr;
}

void ScreenHome::init(TFT_eSPI* tft) {
    tft->fillScreen(SysConfig.colorBg);
    if (_sprPhoto == nullptr) {
        _sprPhoto = new TFT_eSprite(tft);
        _sprPhoto->setColorDepth(16);
        _sprPhoto->createSprite(140, 109);
    }

    drawThemeBitmap(tft, 0, 0, 320, 19, image_Taskbar_pixels);
    drawThemeBitmap(tft, 5, 25, 150, 124, image_TempHumid_Frame_pixels);
    drawThemeBitmap(tft, 5, 155, 310, 85, image_Music_Frame_pixels);

    drawThemeBitmap(tft, PHOTO_FRAME_X, PHOTO_FRAME_Y, PHOTO_FRAME_W, PHOTO_FRAME_H, image_Photos_Frame_pixels);
    if (!_pBufNow)  _pBufNow  = (uint16_t*)malloc(PHOTO_FRAME_W * PHOTO_FRAME_H * 2);
    if (!_pBufNext) _pBufNext = (uint16_t*)malloc(PHOTO_FRAME_W * PHOTO_FRAME_H * 2);
    TJpgDec.setJpgScale(1); 
    TJpgDec.setSwapBytes(false);
    TJpgDec.setCallback(tft_output);

    _prevT = -99; 
    _prevH = -99;

    tft->drawBitmap(19, 47, image_Temp_icon_bits, 32, 32, SysConfig.colorText, SysConfig.colorBg);
    tft->drawBitmap(127, 71, image_Temp_unit_bits, 14, 10, SysConfig.colorText);
    tft->drawBitmap(19, 94, image_Hum_icon_bits, 22, 32, SysConfig.colorText, SysConfig.colorBg);
    tft->drawBitmap(127, 116, image_Hum_unit_bits, 14, 10, SysConfig.colorText);

    _focusItem = FOCUS_PLAY;
    drawFocus(tft, FOCUS_VOL, false, false);
    drawFocus(tft, FOCUS_PREV, false, false);
    drawFocus(tft, FOCUS_PLAY, true, false);
    drawFocus(tft, FOCUS_NEXT, false, false);
    drawFocus(tft, FOCUS_SHUFFLE, false, false);
}

void ScreenHome::setSensor(float t, float h) { _t = t; _h = h; }
void ScreenHome::setMusic(String title, bool playing, int vol, bool shuffle, String time) { 
    _songTitle = title; _isPlaying = playing; _vol = vol; _isShuffle = shuffle; _currentPlaybackTime = time;
}
void ScreenHome::setSystem(String time, String day, String date, bool wifi) {
    _time = time; _day = day; _date = date; _wifi = wifi;
}

void ScreenHome::moveFocus(int direction) {
    if (_isEditing) return;
    
    int next = (int)_focusItem + direction;
    if (next < 0) next = FOCUS_SHUFFLE;
    if (next > FOCUS_SHUFFLE) next = FOCUS_VOL;
    
    _focusItem = (HomeFocusItem)next;
}

void ScreenHome::toggleEdit() {
    _isEditing = !_isEditing;
}

HomeFocusItem ScreenHome::getFocusItem() { return _focusItem; }
bool ScreenHome::isEditing() { return _isEditing; }

void ScreenHome::draw(TFT_eSPI* tft) {
    if(_wifi) {
        tft->drawBitmap(2, 2, image_wifi_connected_bits, 19, 16, SysConfig.colorText, SysConfig.colorPrimary);
    } else {
        tft->drawBitmap(2, 2, image_wifi_not_connected_bits, 19, 16, SysConfig.colorText, SysConfig.colorPrimary);
    }

    tft->fillRect(60, 1, 195, 17, SysConfig.colorPrimary);
    tft->setTextColor(SysConfig.colorText, SysConfig.colorPrimary); 
    tft->setFreeFont(&FreeSansBold9pt7b);
    tft->setTextDatum(TL_DATUM);
    tft->setTextSize(1);
    tft->drawString(_time, 63,1);
    tft->drawString("-", 113, 1);
    tft->drawString(_day, 123, 1);
    tft->drawString(_date, 168, 1);

    tft->setTextColor(SysConfig.colorText, SysConfig.colorBg); 
    tft->setFreeFont(&FreeSansBold9pt7b);
    tft->setTextDatum(TL_DATUM);
    tft->setTextSize(1);
    tft->fillRect(24, 177, 234, 23, SysConfig.colorBg);
    tft->drawString(_songTitle, 24, 177);
    tft->fillRect(260, 177, 44, 23, SysConfig.colorBg);
    tft->drawString(_currentPlaybackTime, 260, 177);

    if (abs(_t - _prevT) > 0.1) { 
        tft->fillRect(55, 55, 68, 26, SysConfig.colorBg);
        tft->setTextSize(2);
        tft->setFreeFont(&FreeSansBold9pt7b);
        tft->setTextColor(SysConfig.colorText, SysConfig.colorBg);
        tft->drawString(String(_t, 1), 55, 53);
        _prevT = _t;
    }
    
    if (abs(_h - _prevH) > 0.1) {
        tft->fillRect(55, 100, 68, 26, SysConfig.colorBg);
        tft->setTextSize(2);
        tft->setFreeFont(&FreeSansBold9pt7b);
        tft->setTextColor(SysConfig.colorText, SysConfig.colorBg);
        tft->drawString(String(_h, 1), 55, 98);
        _prevH = _h;
    }

    if (_lastFocusItem != FOCUS_NONE && _lastFocusItem != _focusItem) {
        drawFocus(tft, _lastFocusItem, false, false); 
    }
    
    drawFocus(tft, _focusItem, true, _isEditing);

    _lastFocusItem = _focusItem;
    _lastEditingState = _isEditing;
    _lastPlayState = _isPlaying;

    drawPhotoWidget(tft);
}

void ScreenHome::drawPhotoWidget(TFT_eSPI* tft) {
    if (!_sprPhoto || !_photoCache || _photoCache->empty() || !_pBufNow || !_pBufNext) return;

    if (!_isFading && (millis() - _photoTimer > SysConfig.photoInterval || _isFirstLoad)) {
        int nextIdx = _photoIdx;
        if (_photoCache->size() > 1) { 
            while (nextIdx == _photoIdx) nextIdx = random(0, _photoCache->size()); 
        } else {
            nextIdx = 0;
        }
        
        decodeImage(nextIdx, _pBufNext);

        if (_isFirstLoad) {
            memcpy(_pBufNow, _pBufNext, PHOTO_FRAME_W * PHOTO_FRAME_H * 2);
            _photoIdx = nextIdx;
            _photoTimer = millis();
            _isFirstLoad = false;
        } else {
            _isFading = true;
            _fadeAlpha = 0;
        }
    }

    _sprPhoto->setSwapBytes(true);

    if (_isFading) {
        _fadeAlpha += FADE_ANIM_STEP; 

        if (_fadeAlpha >= 255) {
            _fadeAlpha = 255;
            _isFading = false;
            _photoTimer = millis();
            
            memcpy(_pBufNow, _pBufNext, PHOTO_FRAME_W * PHOTO_FRAME_H * 2);
        }

        for (int i = 0; i < PHOTO_FRAME_W * PHOTO_FRAME_H; i++) {
            uint16_t pixelOld = _pBufNow[i];
            uint16_t pixelNew = _pBufNext[i];
            
            uint16_t blendedPixel = tft->alphaBlend((uint8_t)_fadeAlpha, pixelNew, pixelOld);
            
            _sprPhoto->drawPixel(i % PHOTO_FRAME_W, i / PHOTO_FRAME_W, blendedPixel);
        }
    } 
    else _sprPhoto->pushImage(0, 0, PHOTO_FRAME_W, PHOTO_FRAME_H, _pBufNow);

    _sprPhoto->pushSprite(PHOTO_FRAME_X + 5, PHOTO_FRAME_Y + 9);
    
    drawThemeBitmap(tft, PHOTO_FRAME_X, PHOTO_FRAME_Y, PHOTO_FRAME_W, PHOTO_FRAME_H, image_Photos_Frame_pixels, ASSET_COLOR_BG);
}

// SCR_SETTINGS
void ScreenSettings::drawFocus(TFT_eSPI* tft, SettingsFocusItem item, bool active) {
    tft->setTextSize(1);
    tft->setFreeFont(&FreeSansBold9pt7b);
    tft->setTextColor(SysConfig.colorText, SysConfig.colorBg);
    tft->fillRect(114, 140, 102, 20, SysConfig.colorBg);

    switch(item) {
        case FOCUS_SET_WEBSERVER:
            if (active) drawThemeBitmap(tft, 67, 93, 40, 40, image_Webserver_Selected_pixels);
            else tft->fillRect(67, 93, 40, 40, SysConfig.colorBg);
            tft->drawBitmap(72, 98, image_Webserver_icon_bits, 30, 32, SysConfig.colorText, SysConfig.colorBg);
            tft->setTextDatum(TL_DATUM);
            tft->setFreeFont(&FreeSansBold9pt7b);
            tft->drawString("Webserver", 114, 141);

            break;
            
        case FOCUS_SET_HOME:
            if (active) drawThemeBitmap(tft, 141, 93, 38, 38, image_Home_Selected_pixels);
            else tft->fillRect(141, 93, 38, 38, SysConfig.colorBg);
            tft->drawBitmap(145, 96, image_Home_icon_bits, 30, 32, SysConfig.colorText, SysConfig.colorBg);
            tft->setTextDatum(TL_DATUM);
            tft->drawString("Home", 135, 141);

            break;

        case FOCUS_SET_RESTART:
            if (active) drawThemeBitmap(tft, 216, 95, 34, 34, image_Restart_Selected_pixels);
            else tft->fillRect(216, 95, 34, 34, SysConfig.colorBg);
            tft->drawBitmap(220, 95, image_Restart_icon_bits, 26, 32, SysConfig.colorText, SysConfig.colorBg);
            tft->setTextDatum(TL_DATUM);
            tft->drawString("Restart", 129, 141);

            break;
        default: break;
    }
}

void ScreenSettings::init(TFT_eSPI* tft) {
    tft->fillScreen(SysConfig.colorBg);
    drawThemeBitmap(tft, 46, 68, 228, 100, image_Settings_Frame_pixels);
    _focusItem = FOCUS_SET_HOME;
    drawFocus(tft, FOCUS_SET_WEBSERVER, false);
    drawFocus(tft, FOCUS_SET_HOME, true);
    drawFocus(tft, FOCUS_SET_RESTART, false);
}

void ScreenSettings::moveFocus(int direction) {
    int next = (int)_focusItem + direction;
    if (next < 0) next = FOCUS_SET_RESTART;
    if (next >= FOCUS_SET_MAX) next = FOCUS_SET_WEBSERVER;
    _focusItem = (SettingsFocusItem)next;
}

SettingsFocusItem ScreenSettings::getFocusItem() { return _focusItem; }

void ScreenSettings::draw(TFT_eSPI* tft) {

    if (_lastFocusItem != FOCUS_SET_NONE && _lastFocusItem != _focusItem) {
        drawFocus(tft, _lastFocusItem, false); 
    }
    
    drawFocus(tft, _focusItem, true);
    _lastFocusItem = _focusItem;
}

// SCR_WEBSERVER
void ScreenWebserver::init(TFT_eSPI* tft) {
    tft->fillScreen(SysConfig.colorBg);
    drawThemeBitmap(tft, 4, 0, 312, 236, image_Webserver_Frame_pixels);

    if (!_isConnected) {
        drawThemeBitmap(tft, 28, 40, 265, 160, image_Warning_Frame_pixels);
        tft->setFreeFont(&FreeSansBold9pt7b);
        tft->setTextColor(SysConfig.colorText, SysConfig.colorBg);
        tft->drawString("WiFi connection error", 67, 52);
        tft->drawString("Join hotspot to configure!", 49, 77);
        _focusItem = FOCUS_WS_CANCEL;
        drawFocus(tft, FOCUS_WS_CANCEL, true);
    }
    else {
        drawThemeBitmap(tft, 21, 19, 278, 64, image_WebserverTitle_pixels);
        drawThemeBitmap(tft, 21, 90, 278, 111, image_WebserverLogs_Frame_pixels);
        tft->setFreeFont(&FreeSansBold9pt7b);
        tft->setTextColor(SysConfig.colorText, SysConfig.colorPrimary);
        tft->drawString("Access Webserver via browser", 28, 28);
        _focusItem = FOCUS_WS_DISABLE;
        drawFocus(tft, FOCUS_WS_DISABLE, true);
        drawFocus(tft, FOCUS_WS_CHANGE_WIFI, false);
    }
    
    _lastFocusItem = FOCUS_WS_MAX;
}

void ScreenWebserver::setAPInfo(String ssid, String pass) { _apSSID = ssid; _apPass = pass; }
void ScreenWebserver::setLocalIP(String ip) { _localIP = ip; }
void ScreenWebserver::setConnectionState(bool connected) { _isConnected = connected; }

void ScreenWebserver::pushLog(String msg) {
    for(int i=0; i<3; i++) _logs[i] = _logs[i+1];
    _logs[3] = msg;
}

void ScreenWebserver::moveFocus(int direction) {
    int next = (int)_focusItem + direction;
    
    if (_isConnected) {
        if (next < FOCUS_WS_DISABLE) next = FOCUS_WS_CHANGE_WIFI;
        if (next > FOCUS_WS_CHANGE_WIFI) next = FOCUS_WS_DISABLE;
    } else {
        next = FOCUS_WS_CANCEL; 
    }
    
    _focusItem = (WebServerFocusItem)next;
}

WebServerFocusItem ScreenWebserver::getFocusItem() { return _focusItem; }

void ScreenWebserver::drawFocus(TFT_eSPI* tft, WebServerFocusItem item, bool active) {
    tft->setTextSize(1);
    tft->setFreeFont(&FreeSansBold9pt7b);
    tft->setTextColor(SysConfig.colorText, SysConfig.colorBg);

    switch(item) {
        case FOCUS_WS_CANCEL:
            if (active) tft->drawBitmap(128, 168, image_Cancel_Selected_bits, 65, 21, SysConfig.colorText, SysConfig.colorBg);
            else tft->fillRect(128, 168, 65, 21, SysConfig.colorBg);
            tft->drawString("Cancel", 131, 172);
            break;

        case FOCUS_WS_DISABLE:
            if (active) tft->drawBitmap(15, 205, image_Disable_Selected_bits, 168, 21, SysConfig.colorText, SysConfig.colorBg);
            else tft->fillRect(15, 205, 168, 21, SysConfig.colorBg);
            tft->drawString("Disable Webserver", 18, 209);
            break;

        case FOCUS_WS_CHANGE_WIFI:
            if (active) tft->drawBitmap(184, 205, image_Change_Selected_bits, 121, 21, SysConfig.colorText, SysConfig.colorBg);
            else tft->fillRect(184, 205, 121, 21, SysConfig.colorBg);
            tft->drawString("Change SSID", 187, 209);
            break;
            
        default: break;
    }
}

void ScreenWebserver::draw(TFT_eSPI* tft) {
    tft->setFreeFont(&FreeSansBold9pt7b);

    if (!_isConnected) {
        tft->setTextColor(SysConfig.colorText, SysConfig.colorBg);
        tft->drawString("SSID:", 54, 122);
        tft->drawString(_apSSID, 113, 122);

        tft->drawString("PASS:", 54, 147);
        tft->drawString(_apPass, 113, 147);
    } 
    else {
        tft->setTextDatum(TL_DATUM);
        tft->setTextColor(SysConfig.colorText, SysConfig.colorPrimary);
        tft->drawString(_localIP, 80, 55);

        tft->fillRect(30, 107, 260, 85, SysConfig.colorBg);
        tft->setTextColor(SysConfig.colorText, SysConfig.colorBg);
        int logY = 113;
        for(int i=0; i<4; i++) {
            if(_logs[i].length() > 0) {
                tft->drawString("- " + _logs[i], 33, logY + (i * 20));
            }
        }
    }

    if (_lastFocusItem != FOCUS_WS_MAX && _lastFocusItem != _focusItem) {
        drawFocus(tft, _lastFocusItem, false); 
    }
    drawFocus(tft, _focusItem, true);
    _lastFocusItem = _focusItem;
}