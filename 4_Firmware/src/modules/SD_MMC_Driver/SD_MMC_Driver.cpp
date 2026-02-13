#include "SD_MMC_Driver.h"

SD_MMC_Driver::SD_MMC_Driver() {
    _sdMutex = NULL;
    _isInitialized = false;
    _debugMode = false;
}

SD_MMC_Driver::~SD_MMC_Driver() {
    if (_sdMutex) vSemaphoreDelete(_sdMutex);
}

void SD_MMC_Driver::debug(bool enable) {
    _debugMode = enable;
}

void SD_MMC_Driver::init(int pin_CLK, int pin_CMD, int pin_D0) {
    if (_sdMutex == NULL) _sdMutex = xSemaphoreCreateMutex();

    SD_MMC.setPins(pin_CLK, pin_CMD, pin_D0);
    
    if (!SD_MMC.begin("/sdcard", true)) {
        Serial.println("[SD_MMC_Driver] Init Failed! Check wiring/Card.");
        _isInitialized = false;
        return;
    }

    uint8_t cardType = SD_MMC.cardType();
    if (cardType == CARD_NONE) {
        Serial.println("[SD_MMC_Driver] No SD Card attached.");
        _isInitialized = false;
        return;
    }

    _isInitialized = true;
    if (_debugMode) {
        Serial.printf("[SD_MMC_Driver] Init Success. Size: %llu MB\n", SD_MMC.cardSize() / (1024 * 1024));
    }
}

void SD_MMC_Driver::selfTest() {
    Serial.println("\n[SD_MMC_Driver] Test:");
    
    if (!_isInitialized) {
        Serial.println("[SD_MMC_Driver] Driver not initialized. Check hardware!");
        return;
    }

    size_t initialPsram = ESP.getFreePsram();
    Serial.printf("[SD_MMC_Driver] Initial Free PSRAM: %d bytes\n", initialPsram);

    const char* testPath = "/test_speed.dat";
    uint32_t startT = millis();
    
    String chunk = ""; 
    for(int i=0; i<1024; i++) chunk += "ABCD";
    
    if (writeFile(testPath, chunk.c_str())) {
        uint32_t duration = millis() - startT;
        Serial.printf("[SD_MMC_Driver] Write 4KB Speed: %d ms\n", duration);
    } else {
        Serial.println("[SD_MMC_Driver] Write Error!");
        return;
    }

    Serial.println("[SD_MMC_Driver] Creating dummy files for Cache Test...");
    writeFile("/test_img.jpg", "simulated_image_data_123456");
    writeFile("/test_log.txt", "simulated_log_data");

    Serial.println("[SD_MMC_Driver] Loading Cache (Filter: .jpg)...");
    loadToCache("/", ".jpg");

    std::vector<FileStruct> files = getFilesFromCache("/");
    bool foundImg = false;
    bool foundTxt = false;

    for (const auto &f : files) {
        Serial.printf("   -> Found in Cache: %s | Size: %d | Loaded: %s\n", 
            f.name.c_str(), f.size, f.isLoaded ? "YES (RAM)" : "NO");
        
        if (f.name.equals("test_img.jpg")) {
            foundImg = true;
            if (f.isLoaded && f.buffer != NULL) {
                Serial.println("[SD_MMC_Driver] Image loaded into PSRAM correctly.");
            } else {
                Serial.println("[SD_MMC_Driver] Image found but Buffer is NULL!");
            }
        }
        if (f.name.equals("test_log.txt")) foundTxt = true;
    }

    if (foundImg && !foundTxt) {
        Serial.println("[SD_MMC_Driver] Filter Logic OK (Only .jpg loaded).");
    } else if (foundTxt) {
        Serial.println("[SD_MMC_Driver] Filter Logic Warning (.txt should be ignored).");
    } else {
        Serial.println("[SD_MMC_Driver] Cache Logic Error (Image not found).");
    }

    Serial.println("[SD_MMC_Driver] Clearing Cache...");
    clearCache();
    
    deleteFile(testPath);
    deleteFile("/test_img.jpg");
    deleteFile("/test_log.txt");

    size_t finalPsram = ESP.getFreePsram();
    Serial.printf("[SD_MMC_Driver] Final Free PSRAM: %d bytes\n", finalPsram);

    if (finalPsram >= initialPsram) {
        Serial.println("[SD_MMC_Driver] No Memory Leak detected.");
    } else {
        Serial.printf("[SD_MMC_Driver] Memory Leak? Lost %d bytes\n", initialPsram - finalPsram);
    }

    Serial.println("[SD_MMC_Driver] Test completed successfully!");
    delay(1000);
}

bool SD_MMC_Driver::lock(uint32_t timeout_ms) {
    if (_sdMutex == NULL) return false;
    return xSemaphoreTake(_sdMutex, pdMS_TO_TICKS(timeout_ms)) == pdTRUE;
}

void SD_MMC_Driver::unlock() {
    if (_sdMutex != NULL) xSemaphoreGive(_sdMutex);
}

int SD_MMC_Driver::findIndexByPath(const String &path) {
    for (size_t i = 0; i < _fileCache.size(); i++) {
        if (_fileCache[i].path.equals(path)) return i;
    }
    return -1;
}

bool SD_MMC_Driver::isImage(const String &filename) {
    String f = filename;
    f.toLowerCase();
    return f.endsWith(".jpg") || f.endsWith(".jpeg") || f.endsWith(".png");
}

bool SD_MMC_Driver::hasExtension(const String &path) {
    int lastDot = path.lastIndexOf('.');
    int lastSlash = path.lastIndexOf('/');
    return (lastDot > lastSlash && lastDot != -1);
}

void SD_MMC_Driver::freeBuffer(int index) {
    if (index >= 0 && index < _fileCache.size()) {
        if (_fileCache[index].buffer != NULL) {
            free(_fileCache[index].buffer); // Release PSRAM
            _fileCache[index].buffer = NULL;
            _fileCache[index].isLoaded = false;
        }
    }
}

void SD_MMC_Driver::clearCache() {
    for (int i = 0; i < _fileCache.size(); i++) {
        freeBuffer(i);
    }
    _fileCache.clear();
    if (_debugMode) Serial.println("[SD_MMC_Driver] Cache Cleared.");
}

void SD_MMC_Driver::loadToCache(String folderPath, String ext) {
    if (!_isInitialized) return;

    if (folderPath.length() > 1 && folderPath.endsWith("/")) {
        folderPath = folderPath.substring(0, folderPath.length() - 1);
    }

    if (lock(2000)) { 
        File root = SD_MMC.open(folderPath);
        if (!root || !root.isDirectory()) {
            if (_debugMode) Serial.println("[SD_MMC_Driver] Cannot open dir: " + folderPath);
            unlock();
            return;
        }

        File file = root.openNextFile();
        while (file) {
            if (!file.isDirectory()) {
                String fname = String(file.name());
                String fPath = (folderPath == "/") ? ("/" + fname) : (folderPath + "/" + fname);
                bool passExt = (ext == "") ? true : fname.endsWith(ext);

                if (passExt) {
                    int idx = findIndexByPath(fPath);
                    
                    if (idx == -1) {
                        FileStruct newItem;
                        newItem.path = fPath;
                        newItem.name = fname;
                        newItem.parent = folderPath;
                        newItem.size = file.size();
                        newItem.buffer = NULL;
                        newItem.isLoaded = false;
                        _fileCache.push_back(newItem);
                        idx = _fileCache.size() - 1;
                    }

                    if (isImage(fname) && !_fileCache[idx].isLoaded && file.size() > 0) {
                        uint8_t* ptr = (uint8_t*)ps_malloc(file.size());
                        
                        if (ptr != NULL) {
                            File fRead = SD_MMC.open(fPath, FILE_READ);
                            if(fRead) {
                                fRead.read(ptr, file.size());
                                fRead.close();
                                _fileCache[idx].buffer = ptr;
                                _fileCache[idx].isLoaded = true;
                                if(_debugMode) Serial.printf("   + [PSRAM] Loaded: %s (%d b)\n", fname.c_str(), file.size());
                            } else {
                                free(ptr);
                            }
                        } else {
                            if(_debugMode) Serial.printf("   ! PSRAM Full/Fail: %s\n", fname.c_str());
                        }
                    }
                }
            }
            file = root.openNextFile();
        }
        root.close();
        unlock();
    }
}

std::vector<String> SD_MMC_Driver::getFileNameList(String path, String filterExt) {
    std::vector<String> list;
    if (lock()) {
        File root = SD_MMC.open(path);
        if (root && root.isDirectory()) {
            File file = root.openNextFile();
            while (file) {
                if (!file.isDirectory()) {
                    String name = String(file.name());
                    if (filterExt == "" || name.endsWith(filterExt)) {
                        list.push_back(name);
                    }
                }
                file = root.openNextFile();
            }
        }
        unlock();
    }
    return list;
}

size_t SD_MMC_Driver::getFileSize(String path) {
    size_t size = 0;
    if (lock()) {
        File f = SD_MMC.open(path);
        if (f) {
            size = f.size();
            f.close();
        }
        unlock();
    }
    return size;
}

bool SD_MMC_Driver::readFileRaw(String path, uint8_t* buffer, size_t size) {
    bool success = false;
    if (lock()) {
        File f = SD_MMC.open(path, FILE_READ);
        if (f) {
            if (f.read(buffer, size) == size) success = true;
            f.close();
        }
        unlock();
    }
    return success;
}

bool SD_MMC_Driver::isDir(String path) {
    bool res = false;
    if (lock()) {
        File f = SD_MMC.open(path);
        if (f && f.isDirectory()) res = true;
        unlock();
    }
    return res;
}

std::vector<FileStruct> SD_MMC_Driver::getFilesFromCache(String path) {
    std::vector<FileStruct> result;
    
    if (path.length() > 1 && path.endsWith("/")) {
        path = path.substring(0, path.length() - 1);
    }

    if (hasExtension(path)) {
        int idx = findIndexByPath(path);
        if (idx != -1) result.push_back(_fileCache[idx]);
    } else {
        for (const auto &item : _fileCache) {
            if (item.parent == path) result.push_back(item);
        }
    }
    return result;
}

bool SD_MMC_Driver::writeFile(String path, const char* message) {
    if (!_isInitialized) return false;
    bool success = false;
    if (lock()) {
        File f = SD_MMC.open(path, FILE_WRITE);
        if (f) {
            if (f.print(message)) success = true;
            f.close();
        }
        unlock();
    }
    return success;
}

String SD_MMC_Driver::readFile(String path) {
    if (!_isInitialized) return "";
    String content = "";
    if (lock()) {
        if (SD_MMC.exists(path)) {
            File f = SD_MMC.open(path, FILE_READ);
            if (f) {
                while(f.available()) content += (char)f.read();
                f.close();
            }
        }
        unlock();
    }
    return content;
}

bool SD_MMC_Driver::deleteFile(String path) {
    if (!_isInitialized) return false;
    bool success = false;
    if (lock()) {
        if (SD_MMC.exists(path)) {
            if (SD_MMC.remove(path)) success = true;
        }
        unlock();
    }
    if (success) {
        int idx = findIndexByPath(path);
        if (idx != -1) {
            freeBuffer(idx);
            _fileCache.erase(_fileCache.begin() + idx);
        }
    }
    return success;
}

bool SD_MMC_Driver::exists(String path) {
    if (!_isInitialized) return false;
    bool res = false;
    if (lock()) {
        res = SD_MMC.exists(path);
        unlock();
    }
    return res;
}

fs::FS& SD_MMC_Driver::getFS() {
    return SD_MMC; 
}