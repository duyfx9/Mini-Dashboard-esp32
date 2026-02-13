#include "TFT_Driver.h"

static TFT_eSPI* __activeTFT = nullptr;
static TFT_eSprite* __activeSprite = nullptr;

bool TFT_Driver::tft_output(int16_t x, int16_t y, uint16_t w, uint16_t h, uint16_t* bitmap) {
    if (__activeSprite != nullptr) {
        __activeSprite->pushImage(x, y, w, h, bitmap);
        return 1;
    }
    if (__activeTFT != nullptr) {
        __activeTFT->pushImage(x, y, w, h, bitmap);
        return 1;
    }
    return 0;
}

TFT_Driver::TFT_Driver() {
    _debugMode = false; 
}

void TFT_Driver::debug(bool enable) { _debugMode = enable; }

void TFT_Driver::init() {
    _tft.init();
    _tft.setRotation(3);
    _tft.setSwapBytes(true);
    _tft.fillScreen(TFT_BLACK);

    TJpgDec.setJpgScale(1);
    TJpgDec.setSwapBytes(true);
    TJpgDec.setCallback(tft_output);
}

void TFT_Driver::drawJpg(const uint8_t* data, size_t len, int x, int y, TFT_eSprite* target) {
    if (data == nullptr || len == 0) return;

    // Thiết lập đích đến (Target)
    __activeSprite = target;
    __activeTFT = (target == nullptr) ? &_tft : nullptr;

    TJpgDec.drawJpg(x, y, data, len);

    __activeSprite = nullptr;
    __activeTFT = nullptr;
}

void TFT_Driver::selfTest() {
    Serial.println("\n[TFT_Driver] Test:");

    uint32_t startParams = millis();
    uint32_t frameCount = 0;
    uint32_t duration = 3000;

    while (millis() - startParams < duration) {
        float progress = (float)(millis() - startParams) / duration;
        uint8_t hue = (uint8_t)(progress * 255);
        uint16_t color = hsvToRgb565(hue, 255, 255);

        _tft.fillScreen(color);
        
        _tft.setTextColor(TFT_WHITE, color); // Màu nền chữ trùng màu nền -> Không nháy
        _tft.setTextSize(2);
        _tft.setCursor(10, 10);
        _tft.print("FPS: ");
        _tft.print((int)(progress * 100));
        
        frameCount++;
    }

    _tft.fillScreen(TFT_BLACK);

    Serial.printf("[TFT_Driver] Avg FPS: %d\n", frameCount / 3);
    Serial.println("[TFT_Driver] Test completed successfully!");
}

int TFT_Driver::width() { return _tft.width(); }
int TFT_Driver::height() { return _tft.height(); }

uint16_t TFT_Driver::hsvToRgb565(uint8_t h, uint8_t s, uint8_t v) {
    uint8_t r, g, b;
    uint8_t region, remainder, p, q, t;

    if (s == 0) {
        r = v; g = v; b = v;
    } else {
        region = h / 43;
        remainder = (h - (region * 43)) * 6; 
        p = (v * (255 - s)) >> 8;
        q = (v * (255 - ((s * remainder) >> 8))) >> 8;
        t = (v * (255 - ((s * (255 - remainder)) >> 8))) >> 8;

        switch (region) {
            case 0: r = v; g = t; b = p; break;
            case 1: r = q; g = v; b = p; break;
            case 2: r = p; g = v; b = t; break;
            case 3: r = p; g = q; b = v; break;
            case 4: r = t; g = p; b = v; break;
            default: r = v; g = p; b = q; break;
        }
    }
    
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}