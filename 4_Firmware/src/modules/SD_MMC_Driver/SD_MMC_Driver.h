/**
 * @file SD_MMC_Driver
 * @author HyTommy
 * @brief SD Card Driver with PSRAM Caching & Thread Safety.
 * @version 1.0
 * @date 2025-25-10
 * @platform ESP32 / Arduino Framework
 * @dependencies
 * - SD_MMC (1-bit mode support)
 * - FS
 * - FreeRTOS (Semaphore)
**/

#ifndef SD_MMC_DRIVER_H
#define SD_MMC_DRIVER_H

#include <Arduino.h>
#include <vector>
#include <SD_MMC.h>
#include <FS.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

struct FileStruct {
    String path;
    String parent;
    String name;
    uint8_t* buffer;
    uint32_t size;
    bool isLoaded;
};

class SD_MMC_Driver {
private:
    bool _debugMode = false;
    bool _isInitialized = false;
    
    SemaphoreHandle_t _sdMutex = NULL;

    std::vector<FileStruct> _fileCache;

    int findIndexByPath(const String &path);
    bool isImage(const String &filename);
    void freeBuffer(int index);
    bool hasExtension(const String &path); 

public:
    SD_MMC_Driver();
    ~SD_MMC_Driver();

    void debug(bool enable);
    
    void init(int pin_CLK, int pin_CMD, int pin_D0);

    void selfTest();

    void loadToCache(String folderPath = "", String ext = "");

    std::vector<FileStruct> getFilesFromCache(String path);

    void clearCache();
    std::vector<String> getFileNameList(String path, String filterExt = "");
    size_t getFileSize(String path);
    bool readFileRaw(String path, uint8_t* buffer, size_t size);
    bool isDir(String path);
    bool writeFile(String path, const char* message);
    String readFile(String path);
    bool deleteFile(String path);
    bool exists(String path);

    fs::FS& getFS();
    
    bool lock(uint32_t timeout_ms = 1000);
    void unlock();
};

#endif // SD_MMC_DRIVER_H