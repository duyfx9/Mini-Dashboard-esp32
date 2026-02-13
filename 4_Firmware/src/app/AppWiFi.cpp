#include "AppWiFi.h"

// ============================================================================
// HTML CONTENT (JS đã được update Polling)
// ============================================================================
const char AppWiFi::index_html[] PROGMEM = R"rawliteral(
<!DOCTYPE HTML><html><head>
  <title>ESP32 WiFi Setup</title>
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <style>
    body { background-color: #f2f2f2; font-family: Arial, sans-serif; display: flex; justify-content: center; align-items: center; height: 100vh; margin: 0; }
    .card { background: white; padding: 2rem; border-radius: 8px; box-shadow: 0 4px 6px rgba(0,0,0,0.1); width: 350px; text-align: center; }
    h2 { margin-top: 0; color: #333; }
    select, input { width: 100%; padding: 10px; margin: 10px 0; border: 1px solid #ddd; border-radius: 4px; box-sizing: border-box; }
    button { width: 100%; background-color: #4CAF50; color: white; padding: 12px; border: none; border-radius: 4px; cursor: pointer; font-size: 16px; margin-top: 10px;}
    button:hover { background-color: #45a049; }
    button:disabled { background-color: #ccc; }
    .status { margin-top: 10px; font-size: 14px; color: #666; }
    .loader { border: 3px solid #f3f3f3; border-top: 3px solid #3498db; border-radius: 50%; width: 20px; height: 20px; animation: spin 1s linear infinite; display: none; margin: 0 auto;}
    @keyframes spin { 0% { transform: rotate(0deg); } 100% { transform: rotate(360deg); } }
  </style>
</head><body>
  <div class="card">
    <h2>WiFi Configuration</h2>
    <div id="loadingScan" class="status">Scanning Networks...</div>
    <select id="ssidSelect" onchange="document.getElementById('ssidInput').value = this.value">
      <option value="" disabled selected>Select Network...</option>
    </select>
    <input type="text" id="ssidInput" placeholder="SSID">
    <input type="password" id="passInput" placeholder="Password">
    <button id="btnConnect" onclick="connectWifi()">Connect</button>
    <div class="loader" id="loader"></div>
    <div id="statusMsg" class="status"></div>
  </div>
<script>
  function scanNetworks() {
      fetch('/scan').then(res => res.json()).then(data => {
        if(data.length > 0) {
            document.getElementById('loadingScan').style.display = 'none';
            const select = document.getElementById('ssidSelect');
            select.innerHTML = '<option value="" disabled selected>Select Network...</option>';
            data.forEach(net => {
              let opt = document.createElement('option');
              opt.value = net.ssid;
              opt.text = `${net.ssid} (${net.rssi}dBm)`;
              select.add(opt);
            });
        } else {
            setTimeout(scanNetworks, 2000);
        }
      }).catch(e => setTimeout(scanNetworks, 2000));
  }
  scanNetworks();

  function connectWifi() {
    const ssid = document.getElementById('ssidInput').value;
    const pass = document.getElementById('passInput').value;
    const btn = document.getElementById('btnConnect');
    const status = document.getElementById('statusMsg');
    const loader = document.getElementById('loader');

    if(!ssid) { alert("Enter SSID"); return; }
    
    btn.disabled = true; loader.style.display = 'block'; status.innerText = "Connecting...";

    const fd = new FormData(); 
    fd.append('ssid', ssid); fd.append('pass', pass);

    fetch('/connect', { method: 'POST', body: fd })
      .then(res => res.json())
      .then(data => {
        if(data.status === "wait") pollStatus();
        else resetUI("Failed to start connection.", false);
      })
      .catch(e => resetUI("Error sending request: " + e, false));
  }

  function pollStatus() {
      setTimeout(() => {
          fetch('/status').then(r => r.json()).then(d => {
              const status = document.getElementById('statusMsg');
              if (d.status === "connecting") {
                  status.innerText = "Attempting... " + Math.floor(d.elapsed/1000) + "s";
                  pollStatus();
              } else if (d.status === "success") {
                  resetUI("Success! IP: " + d.ip + ". Rebooting...", true);
              } else if (d.status === "fail") {
                  resetUI("Connection Failed.", false);
              }
          }).catch(e => pollStatus());
      }, 1000);
  }

  function resetUI(msg, success) {
      const btn = document.getElementById('btnConnect');
      const status = document.getElementById('statusMsg');
      const loader = document.getElementById('loader');
      loader.style.display = 'none';
      status.innerText = msg;
      status.style.color = success ? "green" : "red";
      if(!success) btn.disabled = false;
  }
</script></body></html>
)rawliteral";

const char AppWiFi::dashboard_html[] PROGMEM = R"rawliteral(
<!DOCTYPE HTML><html><head>
  <title>Smart Dashboard</title>
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <style>
    body { font-family: 'Segoe UI', Arial, sans-serif; margin: 0; padding: 20px; background: #f0f2f5; color: #333; }
    .container { max-width: 800px; margin: 0 auto; background: white; padding: 25px; border-radius: 12px; box-shadow: 0 4px 15px rgba(0,0,0,0.05); }
    
    /* Tabs */
    .tabs { display: flex; border-bottom: 2px solid #eee; margin-bottom: 25px; }
    .tab { padding: 12px 24px; cursor: pointer; font-weight: 600; color: #777; transition: 0.3s; }
    .tab:hover { color: #4CAF50; background: #f9f9f9; border-radius: 8px 8px 0 0; }
    .tab.active { color: #4CAF50; border-bottom: 3px solid #4CAF50; margin-bottom: -2px; }
    
    /* Content */
    .content { display: none; animation: fadeIn 0.3s; }
    .content.active { display: block; }
    @keyframes fadeIn { from { opacity: 0; } to { opacity: 1; } }

    /* File List */
    .file-item { display: flex; justify-content: space-between; align-items: center; padding: 12px; border-bottom: 1px solid #eee; }
    .file-item:last-child { border-bottom: none; }
    .file-info { display: flex; align-items: center; }
    .file-item img { width: 48px; height: 48px; object-fit: cover; border-radius: 6px; margin-right: 15px; background: #ddd; }
    .btn-del { background: #ff4d4f; color: white; border: none; padding: 6px 12px; border-radius: 4px; cursor: pointer; transition: 0.2s; }
    .btn-del:hover { background: #d9363e; }

    /* Upload */
    .upload-box { border: 2px dashed #d9d9d9; padding: 40px; text-align: center; border-radius: 8px; margin-top: 20px; background: #fafafa; }
    .progress { height: 10px; background: #eee; border-radius: 5px; margin-top: 15px; overflow: hidden; display: none; }
    .bar { height: 100%; background: #4CAF50; width: 0%; transition: width 0.2s; }

    /* Settings Form */
    .form-group { margin-bottom: 20px; display: flex; align-items: center; justify-content: space-between; }
    .form-group label { font-weight: 500; }
    .form-control { padding: 8px; border: 1px solid #ddd; border-radius: 4px; width: 150px; }
    input[type=color] { padding: 0; width: 60px; height: 35px; border: none; cursor: pointer; }
    
    .btn-action { width: 100%; padding: 12px; border: none; border-radius: 6px; font-size: 16px; font-weight: 600; cursor: pointer; margin-top: 10px; }
    .btn-save { background: #4CAF50; color: white; }
    .btn-save:hover { background: #45a049; }
    .btn-reset { background: #f5f5f5; color: #666; margin-top: 15px; }
    .btn-reset:hover { background: #e0e0e0; }

  </style>
</head><body>
<div class="container">
  <h2 style="text-align:center; margin-bottom:30px;">Smart Configurator</h2>
  
  <div class="tabs">
    <div class="tab active" onclick="sw(this, 'music')">Music</div>
    <div class="tab" onclick="sw(this, 'photos')">Photos</div>
    <div class="tab" onclick="sw(this, 'upload')">Upload</div>
    <div class="tab" onclick="sw(this, 'settings')">Settings</div>
  </div>
  
  <div id="music" class="content active"><ul id="musicList" style="list-style:none; padding:0;">Loading...</ul></div>
  <div id="photos" class="content"><ul id="photosList" style="list-style:none; padding:0;">Loading...</ul></div>
  
  <div id="upload" class="content">
    <div class="upload-box">
      <input type="file" id="fi" multiple style="display:none" onchange="up()">
      <label for="fi" style="cursor:pointer; color:#4CAF50; font-weight:bold; font-size:18px;">Click to Select Files</label>
      <p style="color:#999; margin:10px 0 0;">Supported: .mp3, .wav, .jpg</p>
    </div>
    <div class="progress" id="pb"><div class="bar" id="pf"></div></div>
    <p id="st" style="text-align:center; margin-top:10px;"></p>
  </div>

  <div id="settings" class="content">
    <div class="form-group">
        <label>Primary Color</label>
        <input type="color" id="colPri">
    </div>
    <div class="form-group">
        <label>Text Color</label>
        <input type="color" id="colTxt">
    </div>
    <div class="form-group">
        <label>Background Color</label>
        <input type="color" id="colBg">
    </div>
    <div class="form-group">
        <label>Encoder Sensitivity (1-4)</label>
        <input type="number" id="rotSteps" class="form-control" min="1">
    </div>
    <div class="form-group">
        <label>Photo Interval (ms)</label>
        <input type="number" id="interval" class="form-control" min="1000">
    </div>
    <div class="form-group">
        <label>Default Volume (0-21)</label>
        <input type="number" id="defVol" class="form-control" min="0" max="21">
    </div>

    <button class="btn-action btn-save" onclick="saveSettings()">Save & Reboot</button>
    <button class="btn-action btn-reset" onclick="resetSettings()">Reset to Defaults</button>
  </div>
</div>

<script>
function sw(el, id) {
    document.querySelectorAll('.content').forEach(c => c.classList.remove('active'));
    document.querySelectorAll('.tab').forEach(t => t.classList.remove('active'));
    document.getElementById(id).classList.add('active');
    el.classList.add('active');
    if(id === 'settings') loadSettings();
    else if(id !== 'upload') load(id);
}

function load(type) {
    const listId = (type === 'photos') ? 'photosList' : 'musicList';
    const l = document.getElementById(listId);
    l.innerHTML = '<div style="text-align:center">Loading...</div>';
    
    fetch('/list?type=' + type)
    .then(r => r.json())
    .then(d => {
        l.innerHTML = '';
        if(d.length === 0) l.innerHTML = '<div style="text-align:center; padding:20px; color:#999">No files found.</div>';
        d.forEach(f => {
            let h = `<li class="file-item"><div class="file-info">`;

            if(type === 'photos') {
                h += `<img src="${f.path}" loading="lazy">`;
            }

            h += `<div><strong>${f.name}</strong><br><small style="color:#777">${(f.size/1024).toFixed(1)} KB</small></div></div>`;
            h += `<button class="btn-del" onclick="del('${f.path}', '${type}')">Delete</button></li>`;
            l.innerHTML += h;
        });
    });
}

function del(path, type) {
    if(!confirm("Delete this file?")) return;
    const fd = new FormData(); fd.append('path', path);
    fetch('/delete', { method: 'POST', body: fd }).then(r=>r.json()).then(d=>{ load(type); });
}

function up() {
    const f = document.getElementById('fi').files[0];
    if(!f) return;
    const fd = new FormData(); fd.append("data", f);
    let dir = f.name.match(/\.(mp3|wav)$/i) ? "/widgets/musics/" : (f.name.match(/\.(jpg|jpeg)$/i) ? "/widgets/photos/" : "/");
    document.getElementById('pb').style.display = 'block';
    const xhr = new XMLHttpRequest();
    xhr.open("POST", "/upload?folder=" + dir, true);
    xhr.upload.onprogress = e => document.getElementById('pf').style.width = (e.loaded/e.total)*100 + "%";
    xhr.onload = () => { document.getElementById('st').innerText = "Done!"; setTimeout(()=>load('music'),1000); load('photos'); };
    xhr.send(fd);
}

// --- SETTINGS LOGIC ---
function loadSettings() {
    fetch('/api/get-settings').then(r => r.json()).then(data => {
        document.getElementById('colPri').value = data.colPrimary;
        document.getElementById('colTxt').value = data.colText;
        document.getElementById('colBg').value = data.colBg;
        document.getElementById('interval').value = data.interval;
        document.getElementById('defVol').value = data.vol;
        document.getElementById('rotSteps').value = data.rotSteps;
    });
}

function saveSettings() {
    if(!confirm("Save settings and Reboot device?")) return;
    
    const data = {
        colPrimary: document.getElementById('colPri').value,
        colText: document.getElementById('colTxt').value,
        colBg: document.getElementById('colBg').value,
        interval: document.getElementById('interval').value,
        vol: document.getElementById('defVol').value,
        rotSteps: document.getElementById('rotSteps').value
    };

    fetch('/api/save-settings', {
        method: 'POST',
        headers: {'Content-Type': 'application/json'},
        body: JSON.stringify(data)
    }).then(r => r.json()).then(res => {
        alert("Settings Saved! Device is rebooting...");
    });
}

function resetSettings() {
    if(!confirm("Reset ALL interface settings to default? (Music/Photos will be kept)")) return;
    fetch('/api/reset-settings', {method: 'POST'}).then(r => r.json()).then(res => {
        alert("Reset Done! Device is rebooting...");
    });
}

// Auto load music on start
load('music');
</script></body></html>
)rawliteral";

// ============================================================================
// C++ LOGIC
// ============================================================================

AppWiFi::AppWiFi() {
    _server = new AsyncWebServer(80);
}

AppWiFi::~AppWiFi() {
    if (_server) delete _server;
}

WebConfigData AppWiFi::getTempConfig() {
    return _tempConfig;
}

uint16_t hexToRGB565(String hex) {
    if (hex.startsWith("#")) hex = hex.substring(1);
    long number = strtol(hex.c_str(), NULL, 16);
    uint8_t r = (number >> 16) & 0xFF;
    uint8_t g = (number >> 8) & 0xFF;
    uint8_t b = number & 0xFF;
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

void AppWiFi::init(fs::FS* filesystem, QueueHandle_t queue, int saveEventId, int logEventId, int saveSettingsEventId, int resetSettingsEventId) {
    _fs = filesystem;
    _eventQueue = queue;
    _saveEventId = saveEventId;
    _logEventId = logEventId;
    _saveSettingsEventId = saveSettingsEventId;
    _resetSettingsEventId = resetSettingsEventId;
    _connectStatus = WIFI_STATUS_IDLE;
    _isAPMode = false;
    _scanResults = "[]";
}

void AppWiFi::sendLogToUI(String msg) {
    _latestLog = msg;
    if (_eventQueue) {
        int evt = _logEventId;
        xQueueSend(_eventQueue, &evt, 0);
    }
}

String AppWiFi::getLatestLog() {
    return _latestLog;
}

void AppWiFi::startAP(String ssid, String pass) {
    Serial.println("[AppWiFi] Starting AP Mode...");
    WiFi.mode(WIFI_AP);
    WiFi.softAP(ssid.c_str(), pass.c_str());
    _dnsServer.start(53, "*", WiFi.softAPIP());
    Serial.print("[AppWiFi] AP IP: "); Serial.println(WiFi.softAPIP());
    WiFi.scanNetworks(true);
    setupAPRoutes();
    _server->begin();
    _isAPMode = true;
    _connectStatus = WIFI_STATUS_IDLE;
}

void AppWiFi::stopAP() {
    WiFi.softAPdisconnect(true);
    _isAPMode = false;
    Serial.println("[AppWiFi] AP Mode Stopped.");
}

void AppWiFi::startSTA(String ssid, String pass) {
    _ssid = ssid;
    _pass = pass;
    _isAPMode = false;
    Serial.printf("[AppWiFi] Async Connecting STA to %s...\n", ssid.c_str());
    
    _isAPMode = false; 
    
    WiFi.mode(WIFI_STA);
    WiFi.begin(ssid.c_str(), pass.c_str());

    _connectStatus = WIFI_STATUS_CONNECTING;
    _connectStartTime = millis();
}

void AppWiFi::stopWebserver() { if(_server) _server->end(); }
void AppWiFi::startWebserver() { if(_server) _server->begin(); }

String AppWiFi::getNewSSID() { return _tempSSID; }
String AppWiFi::getNewPass() { return _tempPass; }

void AppWiFi::update() {
    if (_isAPMode) {
        _dnsServer.processNextRequest();
        
        int n = WiFi.scanComplete();
        if (n >= 0) {
            JsonDocument doc; JsonArray array = doc.to<JsonArray>();
            for(int i=0; i<n; ++i) {
                JsonObject obj = array.add<JsonObject>();
                obj["ssid"] = WiFi.SSID(i); obj["rssi"] = WiFi.RSSI(i);
            }
            _scanResults = "";
            serializeJson(doc, _scanResults);
            WiFi.scanDelete(); 
        }
    }

    if (millis() - _lastUpdate < WIFI_CHECK_INTERVAL) return; 
    _lastUpdate = millis();

    if (_connectStatus == WIFI_STATUS_CONNECTING) {
        
        if (WiFi.status() == WL_CONNECTED) {
            _connectStatus = WIFI_STATUS_SUCCESS;
            Serial.print("[AppWiFi] Connect Success! IP: ");
            Serial.println(WiFi.localIP());

            _tempSSID = WiFi.SSID();
            _tempPass = WiFi.psk();

            if (_isAPMode && _eventQueue) {
                Serial.println("[AppWiFi] Config changed via Web -> Request Reboot");
                int evt = _saveEventId;
                xQueueSend(_eventQueue, &evt, 0);
            } 
            else if (!_isAPMode) {
                setupSTARoutes();
            }
        } 
        else if (millis() - _connectStartTime > WIFI_CONNECT_TIMEOUT) { 
            _connectStatus = WIFI_STATUS_FAIL;
            Serial.println("[AppWiFi] Connect Timed out!");
            if (_isAPMode) {
                 Serial.println(" -> Fallback to AP Mode");
                 WiFi.mode(WIFI_AP); 
            } else {
                 Serial.println(" -> System continues without WiFi");
                 WiFi.disconnect();
            }
        }
    }
    else if (!_isAPMode && _connectStatus == WIFI_STATUS_FAIL) {
        if (millis() - _lastRetryTime > WIFI_RETRY_INTERVAL) {
             Serial.println("[AppWiFi] Auto Retrying WiFi...");
             WiFi.begin(_ssid.c_str(), _pass.c_str());
             _connectStatus = WIFI_STATUS_CONNECTING;
             _connectStartTime = millis();
             _lastRetryTime = millis();
        }
    }
}

bool AppWiFi::isConnected() { return WiFi.status() == WL_CONNECTED; }
String AppWiFi::getLocalIP() { return _isAPMode ? WiFi.softAPIP().toString() : WiFi.localIP().toString(); }

void AppWiFi::setupAPRoutes() {
    _server->on("/", HTTP_GET, [this](AsyncWebServerRequest *r){ r->send(200, "text/html", index_html); });

    _server->on("/scan", HTTP_GET, [this](AsyncWebServerRequest *r){
        r->send(200, "application/json", _scanResults);
    });

    _server->on("/connect", HTTP_POST, [this](AsyncWebServerRequest *r){ handleConnect(r); });
    _server->on("/status", HTTP_GET, [this](AsyncWebServerRequest *r){ handleStatus(r); });
    
    _server->on("/generate_204", HTTP_GET, [this](AsyncWebServerRequest *r){ r->send(200, "text/html", index_html); });
    _server->onNotFound([this](AsyncWebServerRequest *r){ r->send(200, "text/html", index_html); });
}

void AppWiFi::setupSTARoutes() {
    _server->on("/", HTTP_GET, [this](AsyncWebServerRequest *r){ r->send(200, "text/html", dashboard_html); });
    _server->on("/list", HTTP_GET, [this](AsyncWebServerRequest *r){ handleFileList(r); });
    _server->on("/delete", HTTP_POST, [this](AsyncWebServerRequest *r){ handleDelete(r); });
    _server->on("/upload", HTTP_POST, [](AsyncWebServerRequest *r){ r->send(200); }, 
        [this](AsyncWebServerRequest *r, String f, size_t i, uint8_t *d, size_t l, bool fin){ handleUpload(r,f,i,d,l,fin); }
    );

    if(_fs) _server->serveStatic("/widgets", *_fs, "/widgets");

    _server->on("/api/get-settings", HTTP_GET, [this](AsyncWebServerRequest *r){ handleGetSettings(r); });
    _server->on("/api/save-settings", HTTP_POST, 
        [](AsyncWebServerRequest *r){}, 
        NULL,
        [this](AsyncWebServerRequest *r, uint8_t *data, size_t len, size_t index, size_t total) {
            static String jsonStr;
            if (index == 0) jsonStr = "";
            for (size_t i = 0; i < len; i++) jsonStr += (char)data[i];
            
            if (index + len == total) {
                JsonDocument doc;
                deserializeJson(doc, jsonStr);
                
                _tempConfig.colPrimary = hexToRGB565(doc["colPrimary"].as<String>());
                _tempConfig.colText    = hexToRGB565(doc["colText"].as<String>());
                _tempConfig.colBg      = hexToRGB565(doc["colBg"].as<String>());
                _tempConfig.interval   = doc["interval"].as<int>();
                _tempConfig.vol        = doc["vol"].as<int>();
                _tempConfig.rotSteps   = doc["rotSteps"].as<int>();
                
                r->send(200, "application/json", "{\"status\":\"ok\"}");
                if (_eventQueue) {
                    int evt = _saveSettingsEventId;
                    xQueueSend(_eventQueue, &evt, 0);
                }
            }
        }
    );
    _server->on("/api/reset-settings", HTTP_POST, [this](AsyncWebServerRequest *r){ 
        handleResetSettings(r); 
    });
}

void AppWiFi::handleConnect(AsyncWebServerRequest *request) {
    String ssid = request->arg("ssid");
    String pass = request->arg("pass");
    
    Serial.printf("[AppWiFi] Request Connect to: %s\n", ssid.c_str());

    WiFi.mode(WIFI_AP_STA);
    WiFi.begin(ssid.c_str(), pass.c_str());

    _connectStatus = WIFI_STATUS_CONNECTING;
    _connectStartTime = millis();

    request->send(200, "application/json", "{\"status\":\"wait\"}");
}

// [NEW] API Polling Status
void AppWiFi::handleStatus(AsyncWebServerRequest *request) {
    JsonDocument doc;
    
    if (_connectStatus == WIFI_STATUS_CONNECTING) {
        doc["status"] = "connecting";
        doc["elapsed"] = millis() - _connectStartTime;
    } 
    else if (_connectStatus == WIFI_STATUS_SUCCESS) {
        doc["status"] = "success";
        doc["ip"] = WiFi.localIP().toString();
    } 
    else if (_connectStatus == WIFI_STATUS_FAIL) {
        doc["status"] = "fail";
    } 
    else {
        doc["status"] = "idle";
    }

    String s; serializeJson(doc, s);
    request->send(200, "application/json", s);
}

void AppWiFi::handleFileList(AsyncWebServerRequest *request) {
    if(!_fs) { request->send(500, "text/plain", "FS Error"); return; }

    if(!request->hasParam("type")) {
        request->send(400, "application/json", "{\"error\":\"Missing type param\"}");
        return; 
    }
    
    String type = request->getParam("type")->value();
    
    // LOG DEBUG
    Serial.printf("[AppWiFi] Request List: %s\n", type.c_str());
    
    String path = (type == "music") ? "/widgets/musics" : "/widgets/photos";
    JsonDocument doc; 
    JsonArray array = doc.to<JsonArray>();
    
    File root = _fs->open(path);
    if(root && root.isDirectory()) {
        File file = root.openNextFile();
        int count = 0;
        while(file) {
            if(!file.isDirectory()) {
                String fname = String(file.name());
                String lowerName = fname;
                
                bool isMusic = (type=="music" && (lowerName.endsWith(".mp3") || lowerName.endsWith(".wav")));
                bool isPhoto = (type=="photos" && (lowerName.endsWith(".jpg") || lowerName.endsWith(".jpeg")));
                
                if(isMusic || isPhoto) {
                    JsonObject obj = array.add<JsonObject>();
                    obj["name"] = fname; 
                    obj["size"] = file.size(); 
                    obj["path"] = path + "/" + fname;
                    count++;
                }
            }
            file = root.openNextFile();
        }
        Serial.printf("[AppWiFi] Found %d files.\n", count);
    } else {
        Serial.printf("[AppWiFi] Failed to open path: %s\n", path.c_str());
    }
    
    String s; 
    serializeJson(doc, s); 
    request->send(200, "application/json", s);
}

void AppWiFi::handleDelete(AsyncWebServerRequest *request) {
    if(!_fs) { request->send(500, "text/plain", "FS Error"); return; }
    
    if (request->hasParam("path", true)) {
        String path = request->getParam("path", true)->value();
        Serial.printf("[AppWiFi] Deleting: %s\n", path.c_str());
        
        if (_fs->exists(path)) {
            _fs->remove(path);
            int lastSlash = path.lastIndexOf('/');
            String filename = (lastSlash >= 0) ? path.substring(lastSlash + 1) : path;
            sendLogToUI("deleted " + filename);

            request->send(200, "application/json", "{\"status\":\"success\"}");
        } else {
            request->send(404, "application/json", "{\"status\":\"fail\", \"msg\":\"File not found\"}");
        }
    } else {
        request->send(400, "application/json", "{\"status\":\"fail\", \"msg\":\"Missing path\"}");
    }
}

void AppWiFi::handleUpload(AsyncWebServerRequest *request, String filename, size_t index, uint8_t *data, size_t len, bool final) {
    if(!_fs) return;
    static File fsUploadFile;
    if(!index){
        Serial.printf("[AppWiFi] Upload Start: %s\n", filename.c_str());
        String folder = "/";
        if (request->hasParam("folder")) folder = request->getParam("folder")->value();
        String path = folder + filename;
        if(!folder.endsWith("/")) path = folder + "/" + filename;
        if(!_fs->exists(folder)) _fs->mkdir(folder);
        fsUploadFile = _fs->open(path, FILE_WRITE);
    }
    if(fsUploadFile) fsUploadFile.write(data, len);
    
    if(final){ 
        if(fsUploadFile) fsUploadFile.close(); 
        Serial.println("[AppWiFi] Upload Done.");
        sendLogToUI("added " + filename);
    }
}

void AppWiFi::handleGetSettings(AsyncWebServerRequest *request) {
    JsonDocument doc;
    
    auto rgb565ToHex = [](uint16_t color) -> String {
        uint8_t r = (color >> 8) & 0xF8; r |= (r >> 5);
        uint8_t g = (color >> 3) & 0xFC; g |= (g >> 6);
        uint8_t b = (color << 3) & 0xFF; b |= (b >> 5);
        char hex[8];
        sprintf(hex, "#%02X%02X%02X", r, g, b);
        return String(hex);
    };

    doc["colPrimary"] = rgb565ToHex(SysConfig.colorPrimary);
    doc["colText"]    = rgb565ToHex(SysConfig.colorText);
    doc["colBg"]      = rgb565ToHex(SysConfig.colorBg);
    doc["interval"]   = SysConfig.photoInterval;
    doc["vol"]        = SysConfig.defaultVol; 
    doc["rotSteps"]   = SysConfig.rotStepsPerEvent;

    String s; serializeJson(doc, s);
    request->send(200, "application/json", s);
}

void AppWiFi::handleResetSettings(AsyncWebServerRequest *request) {
    request->send(200, "application/json", "{\"status\":\"resetting\"}");
    if (_eventQueue) {
        int evt = _resetSettingsEventId;
        xQueueSend(_eventQueue, &evt, 0);
    }
}