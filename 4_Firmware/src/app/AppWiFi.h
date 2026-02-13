/**
 * @file AppWiFi
 * @author HyTommy
 * @brief WiFi and Web Server Management for Smart Dashboard
 * @version 1.0
 * @date 2025-10-25
 * @platform ESP32 / Arduino Framework
**/

#include <Arduino.h>
#include <WiFi.h>
#include <ESPAsyncWebServer.h>
#include <AsyncTCP.h>
#include <DNSServer.h>
#include <ArduinoJson.h>
#include <FS.h>

#include "Config.h"

enum WifiConnectStatus {
    WIFI_STATUS_IDLE = 0,
    WIFI_STATUS_CONNECTING,
    WIFI_STATUS_SUCCESS,
    WIFI_STATUS_FAIL
};

struct WebConfigData {
    String colPrimary;
    String colText;
    String colBg;
    int    vol;
    int    interval;
    int    rotSteps;
};

class AppWiFi {
private:
    AsyncWebServer* _server = nullptr;
    DNSServer _dnsServer;
    fs::FS* _fs = nullptr;
    WebConfigData _tempConfig;
    QueueHandle_t _eventQueue = NULL;
    int _saveEventId = 0;
    int _logEventId = 0;
    int _saveSettingsEventId = 0;
    int _resetSettingsEventId = 0;
    
    unsigned long _lastUpdate = 0;
    unsigned long _lastRetryTime = 0;
    String _latestLog = "";
    
    bool _isAPMode = false;
    String _ssid = "";
    String _pass = "";

    String _tempSSID = "";
    String _tempPass = "";

    String _scanResults = "[]";
    unsigned long _lastScanTime = 0;

    WifiConnectStatus _connectStatus = WIFI_STATUS_IDLE;
    unsigned long _connectStartTime = 0;

    static const char index_html[] PROGMEM;
    static const char dashboard_html[] PROGMEM;

    void setupAPRoutes();
    void setupSTARoutes();
    
    void handleConnect(AsyncWebServerRequest *request);
    void handleStatus(AsyncWebServerRequest *request);
    void handleFileList(AsyncWebServerRequest *request);
    void handleDelete(AsyncWebServerRequest *request);
    void handleUpload(AsyncWebServerRequest *request, String filename, size_t index, uint8_t *data, size_t len, bool final);
    void handleGetSettings(AsyncWebServerRequest *request);
    void handleResetSettings(AsyncWebServerRequest *request);
    void sendLogToUI(String msg);

public:
    AppWiFi();
    ~AppWiFi();

    void init(fs::FS* filesystem, QueueHandle_t queue, int saveEventId, int logEventId, int saveSettingsEventId, int resetSettingsEventId);
    
    void startAP(String ssid, String pass);
    void stopAP();
    void startSTA(String ssid, String pass);
    
    void stopWebserver();
    void startWebserver();
    
    void update(); 
    bool isConnected();
    String getLocalIP();
    String getLatestLog();

    String getNewSSID();
    String getNewPass();
    WebConfigData getTempConfig();
};