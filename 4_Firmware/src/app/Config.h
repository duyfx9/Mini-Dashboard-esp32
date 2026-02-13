#pragma once
#include <Arduino.h>

#define TFT_CS                  4  
#define TFT_MOSI                7
#define TFT_SCLK                15
#define TFT_MISO                16
#define TFT_DC                  6
#define TFT_RST                 5
// Remember to change these pin definitions in TFT_eSPI library user_Setup thingy, turn on USE_HSPI_PORT and TOUCH_CS -1 as well.

#define ENC_CLK                 17
#define ENC_DT                  18
#define ENC_SW                  8

#define I2S_LRC                 9   
#define I2S_BCLK                10  
#define I2S_DOUT                11  

#define I2C_SDA                 12  
#define I2C_SCL                 13

#define SD_MMC_CMD              38
#define SD_MMC_CLK              39
#define SD_MMC_D0               40

#define CONFIG_DIR              "/config.json"

#define WIFI_AP_SSID            "Smart_Dashboard"
#define WIFI_AP_PASS            "12345678"
#define WIFI_CONNECT_TIMEOUT    10000
#define WIFI_CHECK_INTERVAL     500
#define WIFI_RETRY_INTERVAL     10000

#define NTP_SERVER_1            "pool.ntp.org"
#define NTP_SERVER_2            "time.nist.gov"
#define TIME_GMT_OFFSET         (7 * 3600)
#define TIME_DAYLIGHT_OFFSET    0

#define SYSTEM_TARGET_FPS       60
#define SYSTEM_FRAME_TIME       (1000 / SYSTEM_TARGET_FPS)

#define BOOT_ANIM_SPEED         0.015
#define BOOT_TEXT_SPEED         5
#define FADE_ANIM_STEP          25

struct DefaultConfig {
    int colorPrimary =          0xFC00;
    int colorText    =          0xFFFF;
    int colorBg      =          0x0000;
    
    int photoInterval     =     8000;
    int defaultVol        =     15;
    int rotStepsPerEvent  =     1;
};

struct RuntimeConfig {
    int colorPrimary =          0xFC00;
    int colorText    =          0xFFFF;
    int colorBg      =          0x0000;
    
    int photoInterval     =     8000;
    int defaultVol        =     15;
    int rotStepsPerEvent  =     1;
};

extern DefaultConfig DefConfig;
extern RuntimeConfig SysConfig;