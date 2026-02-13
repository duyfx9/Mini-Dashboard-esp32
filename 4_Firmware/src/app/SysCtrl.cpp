#include "SysCtrl.h"

TFT_Driver        drv_tft;
RotaryEncoder_Driver drv_rot;
MAX98357_Driver   drv_audio;
AHT20_Driver      drv_sensor;
SD_MMC_Driver     drv_sd;

DefaultConfig DefConfig;
RuntimeConfig SysConfig;
AppWiFi _appWifi;

SysCtrl::SysCtrl() {
    _inputQueue = NULL;
    _eventQueue = NULL;
    _queueSet = NULL;
    _currentScreen = SCR_BOOT;
}

void sendEvent(QueueHandle_t q, int id) {
    xQueueSend(q, &id, 0);
}

void SysCtrl::init() {
    Serial.begin(115200);
    delay(100);
    Serial.println("[SysCtrl] System Booting...");

    Serial.println("[SysCtrl] Config Time NTP...");
    configTime(TIME_GMT_OFFSET, TIME_DAYLIGHT_OFFSET, NTP_SERVER_1, NTP_SERVER_2);

    // drv_tft.debug(false);
    // drv_rot.debug(false);
    // drv_audio.debug(false);
    // drv_sensor.debug(false);
    // drv_sd.debug(false);

    drv_sd.init(SD_MMC_CLK, SD_MMC_CMD, SD_MMC_D0);
    drv_tft.init();
    drv_rot.init(ENC_DT, ENC_CLK, ENC_SW, 1);
    drv_audio.init(I2S_BCLK, I2S_LRC, I2S_DOUT, &drv_sd.getFS(), 0);
    drv_sensor.init(I2C_SDA, I2C_SCL, 1);

    _tft = &drv_tft;
    _rotary = &drv_rot;
    _audio = &drv_audio;
    _sensor = &drv_sensor;
    _sd = &drv_sd;

    _audio->onFinish([this]() {
        int evt = EVT_AUDIO_EOF;
        xQueueSend(_eventQueue, &evt, 0);
    });

    _inputQueue = xQueueCreate(10, sizeof(int)); 
    _eventQueue  = xQueueCreate(10, sizeof(int));
    _queueSet = xQueueCreateSet(20);
    xQueueAddToSet(_inputQueue, _queueSet);
    xQueueAddToSet(_eventQueue, _queueSet);

    _rotary->setEventQueue(_inputQueue);
    _rotary->mapEvent(ENC_CW,        INPUT_ENC_CW);
    _rotary->mapEvent(ENC_CCW,       INPUT_ENC_CCW);
    _rotary->mapEvent(ENC_CLICK,     INPUT_ENC_CLICK);
    _rotary->mapEvent(ENC_DOUBLE_CLICK, INPUT_ENC_DOUBLE_CLICK);
    _rotary->mapEvent(ENC_LONG_PRESS, INPUT_ENC_LONG_PRESS);

    Serial.println("[SysCtrl] Mounting Config...");
    _config.init(&SD_MMC);

    Serial.println("[SysCtrl] Init AppWiFi...");
    _appWifi.init(&drv_sd.getFS(), _eventQueue, EVT_SAVE_WIFI_CONFIG, EVT_WEBSERVER_LOG, EVT_SAVE_SETTINGS, EVT_RESET_SETTINGS);

    String savedSSID = _config.get<String>("wifi_ssid");
    if (savedSSID.length() > 0) {
        Serial.println("[SysCtrl] Config found. Attempting STA connection...");
        _appWifi.startSTA(savedSSID, _config.get<String>("wifi_pass"));
    } else {
        Serial.println("[SysCtrl] No Config. WiFi stays idle.");
    }
    
    SysConfig.colorPrimary =     _config.get<int>("col_pri");
    SysConfig.colorText    =     _config.get<int>("col_txt");
    SysConfig.colorBg      =     _config.get<int>("col_bg");
    SysConfig.photoInterval =    _config.get<int>("interval");
    SysConfig.defaultVol    =    _config.get<int>("vol");
    SysConfig.rotStepsPerEvent = _config.get<int>("rotSteps");

    drv_rot.setStepsPerEvent(SysConfig.rotStepsPerEvent);

    _currentVol = SysConfig.defaultVol;
    _audio->setVolume(_currentVol);
    Serial.printf("[SysCtrl] Default Volume applied: %d\n", _currentVol);

    randomSeed(millis());

    reloadAssets();

    SCR_Home.setPhotoList(&_photoCache);

    if (!_musicPlaylist.empty()) {
        _currentSongIndex = 0;
    }

    SCR_Boot.init();

    xTaskCreatePinnedToCore(taskWrapper, "SysCtrlTask", 8192, this, 3, &_taskHandle, 1);
    
    Serial.println("[SysCtrl] Ready!");
}

bool SysCtrl::hasExtension(String fileName, String ext) {
    fileName.toLowerCase();
    ext.toLowerCase();
    return fileName.endsWith(ext);
}

String SysCtrl::formatTime(int s) {
    int m = s / 60;
    int sec = s % 60;
    char buf[10];
    sprintf(buf, "%d:%02d", m, sec);
    return String(buf);
}

void SysCtrl::updateSystemTime() {
    // Cập nhật mỗi 1 giây (1000ms)
    if (millis() - _lastTimeUpdate > 10000) {
        _lastTimeUpdate = millis();

        struct tm timeinfo;
        if(!getLocalTime(&timeinfo, 0)){
            if (_currentScreen == SCR_HOME) {
                SCR_Home.setSystem("00:00", "---", "00/00/0000", _appWifi.isConnected());
            }
            return;
        }

        char timeStr[6];
        strftime(timeStr, 6, "%H:%M", &timeinfo);

        char dayStr[10];
        strftime(dayStr, 10, "%a", &timeinfo); 
        for(int i=0; dayStr[i]; i++) dayStr[i] = toupper(dayStr[i]);

        char dateStr[12];
        strftime(dateStr, 12, "%d/%m/%Y", &timeinfo);

        if (_currentScreen == SCR_HOME) SCR_Home.setSystem(String(timeStr), String(dayStr), String(dateStr), _appWifi.isConnected());
    }
}

void SysCtrl::scanMusicFolder() {
    Serial.println("[SysCtrl] Scanning Music...");
    _musicPlaylist.clear();

    std::vector<String> files = drv_sd.getFileNameList("/widgets/musics", ".mp3");

    for (const String& name : files) {
        String fullPath = "/widgets/musics/" + name;
        _musicPlaylist.push_back(fullPath);
        Serial.println("  + Found: " + fullPath);
    }

    Serial.printf("  >> Found %d songs.\n", _musicPlaylist.size());
}

void SysCtrl::loadPhotosToPSRAM() {
    String path = "/widgets/photos";
    Serial.printf("[SysCtrl] Loading Photos from: %s\n", path.c_str());

    if (!psramInit()) {
        Serial.println("[SysCtrl] PSRAM not found!");
        return;
    }

    std::vector<String> fNames = drv_sd.getFileNameList(path, ".jpg");

    if (fNames.empty()) return;

    size_t maxFileSize = 0;
    for (const String& name : fNames) {
        size_t s = drv_sd.getFileSize(path + "/" + name);
        if (s > maxFileSize) maxFileSize = s;
    }

    if (_photoPoolPtr) free(_photoPoolPtr);
    _maxPhotoSlotSize = maxFileSize;
    _photoPoolPtr = (uint8_t*)heap_caps_malloc(_maxPhotoSlotSize * fNames.size(), MALLOC_CAP_SPIRAM);
    _photoCache.clear();

    if (!_photoPoolPtr) return;

    for (int i = 0; i < fNames.size(); i++) {
        String fullPath = path + "/" + fNames[i];
        uint8_t* slotPtr = _photoPoolPtr + (i * _maxPhotoSlotSize);
        size_t actualSize = drv_sd.getFileSize(fullPath);

        if (drv_sd.readFileRaw(fullPath, slotPtr, actualSize)) {
            PhotoItem newItem;
            newItem.name = fNames[i];
            newItem.data = slotPtr;
            newItem.size = actualSize;
            _photoCache.push_back(newItem);
            Serial.printf("  + Slot [%d] Loaded: %s\n", i, fNames[i].c_str());
        }
    }

    Serial.printf("  >> Total %d photos loaded.\n", _photoCache.size());
}

void SysCtrl::reloadAssets() {
    Serial.println("[SysCtrl] Reloading Assets...");

    _musicPlaylist.clear();
    _photoCache.clear();

    File root = drv_sd.getFS().open("/widgets/musics");
    if(root && root.isDirectory()){
        File file = root.openNextFile();
        while(file){
            if(!file.isDirectory()){
                String fname = String(file.name());
                if(fname.endsWith(".mp3") || fname.endsWith(".wav")){
                    _musicPlaylist.push_back("/widgets/musics/" + fname);
                    Serial.println(" + Music: " + fname);
                }
            }
            file = root.openNextFile();
        }
    }
    if (_currentSongIndex >= _musicPlaylist.size()) _currentSongIndex = 0;

    root = drv_sd.getFS().open("/widgets/photos");
    if(root && root.isDirectory()){
        File file = root.openNextFile();
        while(file){
            if(!file.isDirectory()){
                String fname = String(file.name());
                if(fname.endsWith(".jpg") || fname.endsWith(".jpeg")){
                    PhotoItem item;
                    item.name = fname;
                    item.size = file.size();
                    item.data = (uint8_t*)ps_malloc(item.size);
                    if(item.data) {
                        file.read(item.data, item.size);
                        _photoCache.push_back(item);
                        Serial.println(" + Photo: " + fname + " ("+String(item.size)+")");
                    } else {
                         Serial.println(" ! OOM loading photo: " + fname);
                    }
                }
            }
            file = root.openNextFile();
        }
    }

    SCR_Home.setPhotoList(&_photoCache);
    Serial.printf("[SysCtrl] Reload Done. Songs: %d, Photos: %d\n", _musicPlaylist.size(), _photoCache.size());
}

void SysCtrl::playCurrent() {
    if (_musicPlaylist.empty()) return;

    _playbackSeconds = 0;

    String path = _musicPlaylist[_currentSongIndex];
    _audio->play(path.c_str());

    Serial.printf("[SysCtrl] Playing [%d/%d]: %s (Shuffle: %s)\n", 
        _currentSongIndex + 1, _musicPlaylist.size(), 
        path.c_str(), _isShuffle ? "ON" : "OFF");

    requestRender();
}

void SysCtrl::playNext() {
    if (_musicPlaylist.empty()) return;
    int size = _musicPlaylist.size();

    if (_isShuffle && size > 1) {
        int newIndex = _currentSongIndex;
        while (newIndex == _currentSongIndex) {
            newIndex = random(0, size);
        }
        _currentSongIndex = newIndex;
    } else {
        _currentSongIndex++;
        if (_currentSongIndex >= size) _currentSongIndex = 0;
    }
    
    playCurrent();
}

void SysCtrl::playPrev() {
    if (_musicPlaylist.empty()) return;
    int size = _musicPlaylist.size();

    _currentSongIndex--;
    if (_currentSongIndex < 0) _currentSongIndex = size - 1;
    
    playCurrent();
}

void SysCtrl::toggleShuffle() {
    _isShuffle = !_isShuffle;
    Serial.printf("[SysCtrl] Shuffle is now: %s\n", _isShuffle ? "ON" : "OFF");
    requestRender();
}

void SysCtrl::togglePlay() {
    if (!_audio->isPlaying() && _musicPlaylist.size() > 0) {
        playCurrent(); 
    } else {
        _audio->toggle();
        _playbackSeconds = 0;
    }
    requestRender();
}

void SysCtrl::stop() {
    if (_audio->isPlaying()) {
        _audio->toggle();
        _playbackSeconds = 0;
    }
    requestRender();
}

void SysCtrl::taskWrapper(void* _this) {
    ((SysCtrl*)_this)->run();
}

void SysCtrl::run() {
    QueueSetMemberHandle_t activeQueue;
    int evtInt;
    SystemEventID evt;

    while(true) {
        _appWifi.update();
        updateSystemTime();

        activeQueue = xQueueSelectFromSet(_queueSet, pdMS_TO_TICKS(SYSTEM_FRAME_TIME));

        if (activeQueue == _inputQueue) {
            if (xQueueReceive(_inputQueue, &evtInt, 0)) {
                evt = (SystemEventID)evtInt;
                handleInput(evt);

                requestRender();
            }
        } 
        else if (activeQueue == _eventQueue) {
            if (xQueueReceive(_eventQueue, &evtInt, 0)) {
                evt = (SystemEventID)evtInt;

                if (evt == EVT_SCR_HOME) {
                    Serial.println("[SysCtrl] Switch to SCR_HOME");
                    _currentScreen = SCR_HOME;
                    SCR_Home.init(&_tft->_tft);
                }

                if (evt == EVT_SCR_SETTINGS) {
                    Serial.println("[SysCtrl] Switch to SCR_SETTINGS");
                    _currentScreen = SCR_SETTINGS;
                    SCR_Settings.init(&_tft->_tft);
                }

                if (evt == EVT_SCR_WEBSERVER) {
                    _currentScreen = SCR_WEBSERVER;
                    stop();
                    
                    if (_appWifi.isConnected()) {
                        Serial.println("[SysCtrl] WiFi Connected -> Show Dashboard");
                        _appWifi.startWebserver(); 
                        
                        SCR_Webserver.setConnectionState(true);
                        SCR_Webserver.setLocalIP(_appWifi.getLocalIP());
                        SCR_Webserver.pushLog("Session Started");
                    } 
                    else {
                        Serial.println("[SysCtrl] No WiFi -> Enable AP Mode");
                        _appWifi.startAP(WIFI_AP_SSID, WIFI_AP_PASS); 
                        
                        SCR_Webserver.setConnectionState(false);
                        SCR_Webserver.setAPInfo(WIFI_AP_SSID, WIFI_AP_PASS);
                    }
                    
                    SCR_Webserver.init(&_tft->_tft);
                }
                
                if (evt == EVT_AUDIO_EOF) {
                    Serial.println("[SysCtrl] Song Finished -> Auto Next");
                    playNext();
                }

                if (evt == EVT_SYSTEM_REBOOT) {
                    delay(500);
                    ESP.restart();
                }

                if (evt == EVT_SAVE_WIFI_CONFIG) {
                    stop();
                    Serial.println("[SysCtrl] Received request to SAVE WiFi Config.");
                    
                    String newSSID = _appWifi.getNewSSID();
                    String newPass = _appWifi.getNewPass();
                    
                    _config.set("wifi_ssid", newSSID);
                    _config.set("wifi_pass", newPass);
                    
                    Serial.println("[SysCtrl] Config Saved. Rebooting system in 2s...");
                    
                    delay(2000); 
                    ESP.restart();
                }

                if (evt == EVT_WEBSERVER_LOG) {
                    String logMsg = _appWifi.getLatestLog();

                    if (logMsg.length() > 23) {
                        logMsg = logMsg.substring(0, 23);
                    }

                    SCR_Webserver.pushLog(logMsg);

                    if (_currentScreen == SCR_WEBSERVER) {
                        requestRender();
                    }
                }

                if (evt == EVT_SAVE_SETTINGS) {
                    stop();
                    Serial.println("[SysCtrl] Saving Settings...");
                    WebConfigData d = _appWifi.getTempConfig();

                    _config.set("col_pri", d.colPrimary);
                    _config.set("col_txt", d.colText);
                    _config.set("col_bg", d.colBg);
                    _config.set("interval", d.interval);
                    _config.set("vol", d.vol);
                    _config.set("rotSteps", d.rotSteps);
                    
                    Serial.println(" -> Done. Rebooting in 2s...");
                    delay(2000);
                    ESP.restart();
                }

                if (evt == EVT_RESET_SETTINGS) {
                    Serial.println("[SysCtrl] Resetting Settings to Default...");
                    
                    drv_sd.deleteFile(CONFIG_DIR);

                    Serial.println(" -> Done. Rebooting in 2s...");
                    delay(2000);
                    ESP.restart();
                }

                requestRender();
            }
        }

        uint32_t now = millis();

        if (_audio->isPlaying()) {
            if (now - _lastOneSecond >= 1000) {
                _playbackSeconds++;
                _lastOneSecond = now;
            }
        } else {
            _lastOneSecond = now;
        }

        if (now - _lastRenderTime >= SYSTEM_FRAME_TIME && _currentScreen == SCR_BOOT) _isDirty = true;
        if (_currentScreen == SCR_HOME && SCR_Home.isAnimating()) _isDirty = true;

        if (now - _lastRenderTime >= 1000) _isDirty = true;

        if (_isDirty) {
            updateDisplay();
            _isDirty = false;
            _lastRenderTime = now;
        }

        if (_currentScreen == SCR_HOME && SCR_Home.isAnimating()) {
            delay(1); 
        }
    }
}

void SysCtrl::handleInput(SystemEventID evt) {
    switch (_currentScreen) {
        case SCR_BOOT: break;
        case SCR_HOME: logicHome(evt); break;
        case SCR_SETTINGS: logicSettings(evt); break;
        case SCR_WEBSERVER: logicWebserver(evt); break;
        default: break;
    }
}

void SysCtrl::logicHome(SystemEventID evt) {
    bool isEditing = SCR_Home.isEditing();
    HomeFocusItem currentFocus = SCR_Home.getFocusItem();

    switch(evt) {
        case INPUT_ENC_CW:
            if (isEditing && currentFocus == FOCUS_VOL) {
                if (_currentVol < 21) {
                    _currentVol++; 
                    _audio->setVolume(_currentVol);
                }
                requestRender();
            } 
            else {
                SCR_Home.moveFocus(1);
            }
            break;

        case INPUT_ENC_CCW:
            if (isEditing && currentFocus == FOCUS_VOL) {
                if (_currentVol > 0) {
                    _currentVol--;
                    _audio->setVolume(_currentVol);
                }
                requestRender();
            } 
            else {
                SCR_Home.moveFocus(-1);
            }
            break;

        case INPUT_ENC_CLICK:
            switch (currentFocus) {
                case FOCUS_VOL:
                    Serial.println("[SysCtrl] Toggle Vol editing");  
                    SCR_Home.toggleEdit();
                    break;

                case FOCUS_PLAY:
                    Serial.println("[SysCtrl] Play Song");
                    togglePlay();
                    break;

                case FOCUS_NEXT:
                    Serial.println("[SysCtrl] Next Song");
                    playNext();
                    break;

                case FOCUS_PREV:
                    Serial.println("[SysCtrl] Prev Song");
                    playPrev();
                    break;

                case FOCUS_SHUFFLE:
                    Serial.println("[SysCtrl] Toggle Shuffle");
                    toggleShuffle();
                    break;

                default: break;
            }
            break;
            
        case INPUT_ENC_LONG_PRESS:
            sendEvent(_eventQueue, EVT_SCR_SETTINGS);
            requestRender();
            break;
    }
}

void SysCtrl::logicSettings(SystemEventID evt) {
    switch(evt) {
        case INPUT_ENC_CW:
            SCR_Settings.moveFocus(1);
            break;
        case INPUT_ENC_CCW:
            SCR_Settings.moveFocus(-1);
            break;
        case INPUT_ENC_CLICK:
            SettingsFocusItem item = SCR_Settings.getFocusItem();
            if (item == FOCUS_SET_WEBSERVER) {
                sendEvent(_eventQueue, EVT_SCR_WEBSERVER);
            }
            else if (item == FOCUS_SET_RESTART) {
                sendEvent(_eventQueue, EVT_SYSTEM_REBOOT);
            }
            else if (item == FOCUS_SET_HOME) {
                sendEvent(_eventQueue, EVT_SCR_HOME);
            }
            break;
    }
}

void SysCtrl::logicWebserver(SystemEventID evt) {
    switch(evt) {
        case INPUT_ENC_CW:
            SCR_Webserver.moveFocus(1);
            requestRender();
            break;
            
        case INPUT_ENC_CCW:
            SCR_Webserver.moveFocus(-1);
            requestRender();
            break;
            
        case INPUT_ENC_CLICK:
            WebServerFocusItem item = SCR_Webserver.getFocusItem();
            
            if (item == FOCUS_WS_CANCEL) {
                Serial.println("[SysCtrl] Cancel Setup -> Back to Settings");
                _appWifi.stopAP(); 
                
                sendEvent(_eventQueue, EVT_SCR_SETTINGS);
            }
            else if (item == FOCUS_WS_DISABLE) {
                Serial.println("[SysCtrl] Disable Webserver -> Back to Settings");
                _appWifi.stopWebserver(); 
                
                sendEvent(_eventQueue, EVT_SCR_SETTINGS);
            }
            else if (item == FOCUS_WS_CHANGE_WIFI) {
                Serial.println("[SysCtrl] Change SSID requested -> Switching to AP");
                _appWifi.startAP(WIFI_AP_SSID, WIFI_AP_PASS); 
                
                SCR_Webserver.setConnectionState(false);
                SCR_Webserver.setAPInfo(WIFI_AP_SSID, WIFI_AP_PASS);
                SCR_Webserver.init(&_tft->_tft);
                
                requestRender();
            }
            break;
    }
}


void SysCtrl::updateDisplay() {
    if (_currentScreen == SCR_BOOT) {
        SCR_Boot.draw(&_tft->_tft);
        
        if (SCR_Boot.isFinished) {
            sendEvent(_eventQueue, EVT_SCR_HOME);
        }
    } 
    else if (_currentScreen == SCR_HOME) {
        SensorData d = _sensor->getData();
        SCR_Home.setSensor(d.temperature, d.humidity);
        
        String currentTitle = "No Music";
        if (!_musicPlaylist.empty()) {
            String path = _musicPlaylist[_currentSongIndex];
            int lastSlash = path.lastIndexOf('/');
            currentTitle = path.substring(lastSlash + 1);
        }
        SCR_Home.setMusic(
            currentTitle,
            _audio->isPlaying(),
            _currentVol,
            _isShuffle,
            formatTime(_playbackSeconds)
        );
        
        SCR_Home.draw(&_tft->_tft);
    }
    else if (_currentScreen == SCR_SETTINGS) {
        SCR_Settings.draw(&_tft->_tft);
    }
    else if (_currentScreen == SCR_WEBSERVER) {
        SCR_Webserver.draw(&_tft->_tft);
    }
}

void SysCtrl::requestRender() {
    _isDirty = true;
}