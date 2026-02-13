#include "MAX98357_Driver.h"

static MAX98357_Driver* __audioInstance = nullptr;

void audio_eof_mp3(const char *info) {
    if (__audioInstance) __audioInstance->_handleEOF();
}
void audio_info(const char *info) {
    if (__audioInstance) __audioInstance->_handleInfo(info);
}

MAX98357_Driver::MAX98357_Driver() {
    _debugMode = false;
    _isInitialized = false;
    _defaultVol = 10;
    _fs = nullptr;
    _audio = nullptr;
    _cmdQueue = NULL;
}

MAX98357_Driver::~MAX98357_Driver() {
    if (_audio) delete _audio;
}

void MAX98357_Driver::debug(bool enable) { _debugMode = enable; }
void MAX98357_Driver::setInitialVolume(uint8_t vol) { _defaultVol = vol; }
void MAX98357_Driver::onFinish(std::function<void()> cb) { _cbOnFinish = cb; }
void MAX98357_Driver::onError(std::function<void(const char*)> cb) { _cbOnError = cb; }

void MAX98357_Driver::init(int pin_bclk, int pin_lrc, int pin_dout, fs::FS* fs, int core) {
    _fs = fs;
    _pinBCLK = pin_bclk;
    _pinLRC = pin_lrc;
    _pinDOUT = pin_dout;
    __audioInstance = this;

    if (_audio == nullptr) _audio = new Audio();
    _audio->setPinout(_pinBCLK, _pinLRC, _pinDOUT);
    _audio->setVolume(_defaultVol);
    
    if (_cmdQueue == NULL) _cmdQueue = xQueueCreate(10, sizeof(AudioCommand));

    _isInitialized = true;

    if(_debugMode) Serial.printf("[MAX98357_Driver] Init I2S Pins: BCLK=%d, LRC=%d, DOUT=%d\n", _pinBCLK, _pinLRC, _pinDOUT);

    if(core == -1) xTaskCreate(taskWrapper, "MAX98357Task", 8192, this, 4, &_taskHandle);
    else xTaskCreatePinnedToCore(taskWrapper, "MAX98357Task", 8192, this, 4, &_taskHandle, core);
}

void MAX98357_Driver::taskWrapper(void* _this) {
    ((MAX98357_Driver*)_this)->run();
}

void MAX98357_Driver::run() {
    AudioCommand cmd;
    
    while (true) {
        if (_audio) _audio->loop();

        if (xQueueReceive(_cmdQueue, &cmd, 0) == pdTRUE) {
            
            if (_debugMode) {
                const char* cmdName = "UNKNOWN";
                switch(cmd.type) {
                    case CMD_TOGGLE:    cmdName = "TOGGLE"; break;
                    case CMD_SET_VOLUME:cmdName = "SET_VOL"; break;
                }
                // Nếu là Play file thì in đường dẫn, Volume thì in giá trị
                if (cmd.type == CMD_PLAY_FILE) {
                    Serial.printf("[AudioDriver] CMD: %s | File: %s\n", cmdName, cmd.path);
                } else if (cmd.type == CMD_SET_VOLUME) {
                    Serial.printf("[AudioDriver] CMD: %s | Val: %d\n", cmdName, cmd.value);
                } else {
                    Serial.printf("[AudioDriver] CMD: %s\n", cmdName);
                }
            }

            switch (cmd.type) {
                case CMD_PLAY_FILE:
                    if (_fs && _audio) {
                        _audio->stopSong();
                        if (_audio->connecttoFS(*_fs, cmd.path)) {
                            _currentState = AUDIO_PLAYING;
                            if(_debugMode) Serial.printf("[MAX98357_Driver] Playing: %s\n", cmd.path);
                        } else {
                            if(_debugMode) Serial.println("[MAX98357_Driver] File Open Failed");
                        }
                    }
                    break;

                case CMD_TOGGLE:
                    if (_audio) {
                        _audio->pauseResume();
                        _currentState = _audio->isRunning() ? AUDIO_PLAYING : AUDIO_STOPPED;
                    }
                    break;

                case CMD_SET_VOLUME:
                    if (_audio) _audio->setVolume(cmd.value);
                    break;
            }
        }

        if (_currentState != AUDIO_PLAYING) {
            vTaskDelay(pdMS_TO_TICKS(10));
        } else {
            vTaskDelay(1);
        }
    }
}

void MAX98357_Driver::selfTest() {
    Serial.println("\n[MAX98357_Driver] Test:");
    
    if (!_isInitialized) {
        Serial.println("[MAX98357_Driver] Init first!");
        return;
    }

    if (_taskHandle) vTaskSuspend(_taskHandle);
    if (_audio) { delete _audio; _audio = nullptr; }
    i2s_driver_uninstall(I2S_NUM_0); 

    i2s_config_t i2s_config = {
        .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX),
        .sample_rate = 44100,
        .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
        .channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT,
        .communication_format = I2S_COMM_FORMAT_STAND_I2S,
        .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
        .dma_buf_count = 8,
        .dma_buf_len = 64,
        .use_apll = false
    };
    i2s_pin_config_t pin_config = {
        .bck_io_num = _pinBCLK,
        .ws_io_num = _pinLRC,
        .data_out_num = _pinDOUT,
        .data_in_num = I2S_PIN_NO_CHANGE
    };

    i2s_driver_install(I2S_NUM_0, &i2s_config, 0, NULL);
    i2s_set_pin(I2S_NUM_0, &pin_config);
    i2s_set_clk(I2S_NUM_0, 44100, I2S_BITS_PER_SAMPLE_16BIT, I2S_CHANNEL_STEREO);

    const int frequency = 440; 
    const int amplitude = 10000;
    unsigned long start = millis();
    size_t bytes_written;
    
    while (millis() - start < 2000) {
        for (int i = 0; i < 100; i++) {
            int16_t sample = (int16_t)(amplitude * sin(2 * PI * frequency * (micros() / 1000000.0)));
            int16_t stereo_buffer[2] = {sample, sample}; 
            i2s_write(I2S_NUM_0, stereo_buffer, sizeof(stereo_buffer), &bytes_written, portMAX_DELAY);
        }
        vTaskDelay(1); 
    }

    i2s_driver_uninstall(I2S_NUM_0);
    
    _audio = new Audio();
    _audio->setPinout(_pinBCLK, _pinLRC, _pinDOUT);
    _audio->setVolume(_defaultVol);
    
    if (_taskHandle) vTaskResume(_taskHandle);
    Serial.println("[MAX98357_Driver] Test completed successfully!");
}

void MAX98357_Driver::sendCommand(AudioCommand cmd) {
    if (_cmdQueue) xQueueSend(_cmdQueue, &cmd, 0);
}

void MAX98357_Driver::play(const char* filepath) {
    AudioCommand cmd;
    cmd.type = CMD_PLAY_FILE;
    strncpy(cmd.path, filepath, sizeof(cmd.path) - 1);
    cmd.path[sizeof(cmd.path) - 1] = '\0';
    sendCommand(cmd);
}

void MAX98357_Driver::toggle() { 
    AudioCommand cmd; cmd.type = CMD_TOGGLE; cmd.path[0] = '\0'; cmd.value = 0; sendCommand(cmd);
}

void MAX98357_Driver::setVolume(uint8_t vol) { 
    AudioCommand cmd; cmd.type = CMD_SET_VOLUME; cmd.path[0] = '\0'; cmd.value = vol; sendCommand(cmd);
}

bool MAX98357_Driver::isPlaying() { return _currentState == AUDIO_PLAYING; }
uint32_t MAX98357_Driver::getCurrentTime() { return _audio ? _audio->getAudioCurrentTime() : 0; }
uint32_t MAX98357_Driver::getTotalDuration() { return _audio ? _audio->getAudioFileDuration() : 0; }
uint8_t MAX98357_Driver::getVolume() { return _audio ? _audio->getVolume() : 0; }

void MAX98357_Driver::_handleEOF() {
    if (_debugMode) Serial.println("[Audio] EOF");
    _currentState = AUDIO_STOPPED;
    if (_cbOnFinish) _cbOnFinish();
}

void MAX98357_Driver::_handleInfo(const char* info) {
    if (_debugMode && (strstr(info, "Error") || strstr(info, "fail"))) {
        Serial.printf("[Audio ERR] %s\n", info);
        if (_cbOnError) _cbOnError(info);
    }
}