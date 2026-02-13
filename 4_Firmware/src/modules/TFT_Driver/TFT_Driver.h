/**
 * @file TFT_Driver
 * @author HyTommy
 * @brief TFT display driver for 3.2 inch screen.
 * @version 1.0
 * @date 2025-25-10
 * @platform ESP32 / Arduino Framework
 * @dependencies
 * - TFT_eSPI (TFT Display Control)
 * - TJpg_Decoder (JPEG Image Decoding)
**/

#ifndef TFT_DRIVER_H
#define TFT_DRIVER_H

#include <Arduino.h>
#include <TFT_eSPI.h>
#include <TJpg_Decoder.h>
#include <FS.h>

class TFT_Driver {
private:
    bool _debugMode = false; 

    uint16_t hsvToRgb565(uint8_t h, uint8_t s, uint8_t v);
    static bool tft_output(int16_t x, int16_t y, uint16_t w, uint16_t h, uint16_t* bitmap);
    
public:
    TFT_eSPI _tft = TFT_eSPI();
    TFT_Driver();

    void debug(bool enable);
    void init();
    void selfTest();

    void drawJpg(const uint8_t* data, size_t len, int x, int y, TFT_eSprite* target = nullptr);
    // void drawJpgArray(const uint8_t* data, size_t len, int x, int y);
    int width();
    int height();
};

#endif // TFT_DRIVER_H