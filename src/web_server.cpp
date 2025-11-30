#include "web_server.h"
#include "wifi_sniffer.h"

// Global instance
MacSenseWebServer WebUI;

// Embedded HTML (minimal fallback if no filesystem)
static const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1">
    <title>MacSense</title>
    <style>
        * { box-sizing: border-box; margin: 0; padding: 0; }
        body { font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, sans-serif; background: #1a1a2e; color: #eee; }
        .container { max-width: 1200px; margin: 0 auto; padding: 20px; }
        h1 { color: #00d9ff; margin-bottom: 20px; }
        .card { background: #16213e; border-radius: 10px; padding: 20px; margin-bottom: 20px; }
        .card h2 { color: #00d9ff; margin-bottom: 15px; font-size: 1.2em; }
        .stats { display: grid; grid-template-columns: repeat(auto-fit, minmax(150px, 1fr)); gap: 15px; }
        .stat { background: #0f3460; padding: 15px; border-radius: 8px; text-align: center; }
        .stat-value { font-size: 2em; color: #00d9ff; }
        .stat-label { font-size: 0.85em; color: #888; }
        table { width: 100%; border-collapse: collapse; }
        th, td { padding: 12px; text-align: left; border-bottom: 1px solid #0f3460; }
        th { color: #00d9ff; }
        .present { color: #00ff88; }
        .absent { color: #ff6b6b; }
        .random { color: #ffa500; font-style: italic; }
        .btn { background: #00d9ff; color: #1a1a2e; border: none; padding: 10px 20px; border-radius: 5px; cursor: pointer; font-weight: bold; }
        .btn:hover { background: #00b8d9; }
        .btn-danger { background: #ff6b6b; }
        .btn-success { background: #00ff88; }
        .learning { animation: pulse 1s infinite; }
        @keyframes pulse { 0%, 100% { opacity: 1; } 50% { opacity: 0.5; } }
        #learningStatus { display: none; background: #ffa500; color: #000; padding: 10px; border-radius: 5px; margin-bottom: 20px; }
        #learningStatus.active { display: block; }
    </style>
</head>
<body>
    <div class="container">
        <h1>MacSense Dashboard</h1>

        <div id="learningStatus" class="learning">
            Learning Mode Active - <span id="learningTime">60</span>s remaining
            <button class="btn btn-danger" onclick="stopLearning()">Stop</button>
        </div>

        <div class="card">
            <h2>System Status</h2>
            <div class="stats">
                <div class="stat">
                    <div class="stat-value" id="devicesPresent">-</div>
                    <div class="stat-label">Devices Present</div>
                </div>
                <div class="stat">
                    <div class="stat-value" id="totalDevices">-</div>
                    <div class="stat-label">Known Devices</div>
                </div>
                <div class="stat">
                    <div class="stat-value" id="probeCount">-</div>
                    <div class="stat-label">Probes Captured</div>
                </div>
                <div class="stat">
                    <div class="stat-value" id="channel">-</div>
                    <div class="stat-label">WiFi Channel</div>
                </div>
            </div>
        </div>

        <div class="card">
            <h2>Known Devices</h2>
            <button class="btn" onclick="startLearning()">Start Learning Mode (60s)</button>
            <table>
                <thead>
                    <tr><th>Name</th><th>MAC</th><th>Vendor</th><th>Status</th><th>RSSI</th><th>Actions</th></tr>
                </thead>
                <tbody id="deviceList"></tbody>
            </table>
        </div>

        <div class="card">
            <h2>Recent Detections</h2>
            <button class="btn" onclick="clearRecent()">Clear</button>
            <table>
                <thead>
                    <tr><th>MAC</th><th>SSID</th><th>RSSI</th><th>Type</th></tr>
                </thead>
                <tbody id="recentList"></tbody>
            </table>
        </div>
    </div>

    <script>
        function updateStatus() {
            fetch('/api/status').then(r => r.json()).then(data => {
                document.getElementById('devicesPresent').textContent = data.present;
                document.getElementById('totalDevices').textContent = data.known;
                document.getElementById('probeCount').textContent = data.probes;
                document.getElementById('channel').textContent = data.channel;

                const ls = document.getElementById('learningStatus');
                if (data.learning) {
                    ls.classList.add('active');
                    document.getElementById('learningTime').textContent = Math.ceil(data.learningTimeLeft / 1000);
                } else {
                    ls.classList.remove('active');
                }
            });
        }

        function updateDevices() {
            fetch('/api/devices').then(r => r.json()).then(devices => {
                const tbody = document.getElementById('deviceList');
                tbody.innerHTML = '';
                devices.forEach(d => {
                    const tr = document.createElement('tr');
                    tr.innerHTML = `
                        <td>${d.name}</td>
                        <td><code>${d.mac}</code></td>
                        <td>${d.vendor || '-'}</td>
                        <td class="${d.present ? 'present' : 'absent'}">${d.present ? 'Present' : 'Away'}</td>
                        <td>${d.present ? d.lastRssi + ' dBm' : '-'}</td>
                        <td><button class="btn btn-danger" onclick="deleteDevice('${d.mac}')">Delete</button></td>
                    `;
                    tbody.appendChild(tr);
                });
            });
        }

        function updateRecent() {
            fetch('/api/recent').then(r => r.json()).then(recent => {
                const tbody = document.getElementById('recentList');
                tbody.innerHTML = '';
                recent.slice(0, 20).forEach(r => {
                    const tr = document.createElement('tr');
                    tr.className = r.isRandom ? 'random' : (r.isKnown ? '' : '');
                    tr.innerHTML = `
                        <td><code>${r.mac}</code></td>
                        <td>${r.ssid || '(broadcast)'}</td>
                        <td>${r.rssi} dBm</td>
                        <td>${r.isRandom ? 'Random' : (r.isKnown ? 'Known' : 'Unknown')}</td>
                    `;
                    tbody.appendChild(tr);
                });
            });
        }

        function startLearning() {
            fetch('/api/learning/start', { method: 'POST' });
        }

        function stopLearning() {
            fetch('/api/learning/stop', { method: 'POST' });
        }

        function deleteDevice(mac) {
            if (confirm('Delete device ' + mac + '?')) {
                fetch('/api/device?mac=' + encodeURIComponent(mac), { method: 'DELETE' })
                    .then(() => updateDevices());
            }
        }

        function clearRecent() {
            fetch('/api/recent', { method: 'DELETE' }).then(() => updateRecent());
        }

        setInterval(updateStatus, 2000);
        setInterval(updateDevices, 5000);
        setInterval(updateRecent, 3000);
        updateStatus();
        updateDevices();
        updateRecent();
    </script>
</body>
</html>
)rawliteral";

MacSenseWebServer::MacSenseWebServer(uint16_t port)
    : _server(port)
    , _running(false) {
}

bool MacSenseWebServer::begin() {
    DEBUG_PRINTLN("[WebUI] Starting web server...");

    // Setup routes
    _server.on("/", HTTP_GET, [this]() { handleRoot(); });
    _server.on("/api/status", HTTP_GET, [this]() { handleApiStatus(); });
    _server.on("/api/devices", HTTP_GET, [this]() { handleApiDevices(); });
    _server.on("/api/device", HTTP_GET, [this]() { handleApiDevice(); });
    _server.on("/api/device", HTTP_POST, [this]() { handleApiDevice(); });
    _server.on("/api/device", HTTP_DELETE, [this]() { handleApiDeleteDevice(); });
    _server.on("/api/recent", HTTP_GET, [this]() { handleApiRecent(); });
    _server.on("/api/recent", HTTP_DELETE, [this]() { Tracker.clearRecent(); sendJson(200, "{\"ok\":true}"); });
    _server.on("/api/actions", HTTP_GET, [this]() { handleApiActions(); });
    _server.on("/api/action", HTTP_GET, [this]() { handleApiAction(); });
    _server.on("/api/action", HTTP_POST, [this]() { handleApiAction(); });
    _server.on("/api/action", HTTP_DELETE, [this]() { handleApiDeleteAction(); });
    _server.on("/api/action/execute", HTTP_POST, [this]() { handleApiExecuteAction(); });
    _server.on("/api/learning/start", HTTP_POST, [this]() { handleApiLearningStart(); });
    _server.on("/api/learning/stop", HTTP_POST, [this]() { handleApiLearningStop(); });
    _server.on("/api/config", HTTP_GET, [this]() { handleApiConfig(); });
    _server.on("/api/config", HTTP_POST, [this]() { handleApiConfig(); });
    _server.on("/api/reboot", HTTP_POST, [this]() { handleApiReboot(); });

    _server.onNotFound([this]() { handleNotFound(); });

    _server.begin();
    _running = true;

    DEBUG_PRINTF("[WebUI] Server started on port %d\n", WEB_SERVER_PORT);
    return true;
}

void MacSenseWebServer::stop() {
    _server.stop();
    _running = false;
}

void MacSenseWebServer::handle() {
    if (_running) {
        _server.handleClient();
    }
}

bool MacSenseWebServer::isRunning() const {
    return _running;
}

String MacSenseWebServer::getLocalIP() const {
    return WiFi.localIP().toString();
}

void MacSenseWebServer::handleRoot() {
    // Try to serve from filesystem first
    if (FILESYSTEM.exists("/index.html")) {
        handleStaticFile("/index.html", "text/html");
    } else {
        // Serve embedded HTML
        _server.send_P(200, "text/html", INDEX_HTML);
    }
}

void MacSenseWebServer::handleNotFound() {
    // Try filesystem for static files
    String path = _server.uri();
    if (FILESYSTEM.exists(path)) {
        String contentType = "text/plain";
        if (path.endsWith(".html")) contentType = "text/html";
        else if (path.endsWith(".css")) contentType = "text/css";
        else if (path.endsWith(".js")) contentType = "application/javascript";
        else if (path.endsWith(".json")) contentType = "application/json";
        else if (path.endsWith(".png")) contentType = "image/png";
        else if (path.endsWith(".ico")) contentType = "image/x-icon";

        handleStaticFile(path.c_str(), contentType.c_str());
        return;
    }

    sendError(404, "Not found");
}

void MacSenseWebServer::handleApiStatus() {
    JsonDocument doc;

    doc["uptime"] = millis() / 1000;
    doc["freeHeap"] = ESP.getFreeHeap();
    doc["known"] = Tracker.getDeviceCount();
    doc["present"] = Tracker.getPresentCount();
    doc["probes"] = Sniffer.getProbeCount();
    doc["packets"] = Sniffer.getPacketCount();
    doc["channel"] = Sniffer.getChannel();
    doc["sniffing"] = Sniffer.isRunning();
    doc["learning"] = Tracker.isLearning();
    doc["learningMode"] = (int)Tracker.getLearningMode();
    doc["learningTimeLeft"] = Tracker.getLearningTimeLeft();
    doc["ip"] = WiFi.localIP().toString();
    doc["rssi"] = WiFi.RSSI();

    // Include learning candidate info if in strongest mode
    if (Tracker.isLearning()) {
        const LearningCandidate* candidate = Tracker.getLearningCandidate();
        if (candidate->valid) {
            JsonObject cand = doc["candidate"].to<JsonObject>();
            cand["mac"] = formatMac(candidate->mac);
            cand["rssi"] = candidate->peakRssi;
            cand["vendor"] = candidate->vendor;
        }
    }

    String output;
    serializeJson(doc, output);
    sendJson(200, output);
}

void MacSenseWebServer::handleApiDevices() {
    String output;
    Tracker.exportJson(output);
    sendJson(200, output);
}

void MacSenseWebServer::handleApiDevice() {
    if (_server.method() == HTTP_POST) {
        // Add/update device
        if (!_server.hasArg("plain")) {
            sendError(400, "Missing body");
            return;
        }

        JsonDocument doc;
        DeserializationError error = deserializeJson(doc, _server.arg("plain"));
        if (error) {
            sendError(400, "Invalid JSON");
            return;
        }

        uint8_t mac[6];
        String macStr = doc["mac"] | "";
        parseMac(macStr, mac);

        const char* name = doc["name"] | "Device";
        DeviceCategory category = (DeviceCategory)(doc["category"] | 0);

        if (Tracker.addDevice(mac, name, category)) {
            // Set actions if provided
            if (doc.containsKey("actionArrive") || doc.containsKey("actionLeave")) {
                Tracker.setDeviceActions(mac,
                    doc["actionArrive"] | 0,
                    doc["actionLeave"] | 0);
            }
            sendJson(200, "{\"ok\":true}");
        } else {
            sendError(500, "Failed to add device");
        }
    } else {
        // Get single device
        if (!_server.hasArg("mac")) {
            sendError(400, "Missing mac parameter");
            return;
        }

        uint8_t mac[6];
        parseMac(_server.arg("mac"), mac);
        DeviceInfo* dev = Tracker.getDevice(mac);

        if (!dev) {
            sendError(404, "Device not found");
            return;
        }

        JsonDocument doc;
        doc["mac"] = formatMac(dev->mac);
        doc["name"] = dev->name;
        doc["category"] = (int)dev->category;
        doc["present"] = dev->present;
        doc["lastRssi"] = dev->lastRssi;
        doc["seenCount"] = dev->seenCount;
        doc["vendor"] = Tracker.getVendor(dev->mac);

        String output;
        serializeJson(doc, output);
        sendJson(200, output);
    }
}

void MacSenseWebServer::handleApiDeleteDevice() {
    if (!_server.hasArg("mac")) {
        sendError(400, "Missing mac parameter");
        return;
    }

    uint8_t mac[6];
    parseMac(_server.arg("mac"), mac);

    if (Tracker.removeDevice(mac)) {
        sendJson(200, "{\"ok\":true}");
    } else {
        sendError(404, "Device not found");
    }
}

void MacSenseWebServer::handleApiRecent() {
    JsonDocument doc;
    JsonArray arr = doc.to<JsonArray>();

    const RecentDetection* recent = Tracker.getRecentDetections();
    int count = Tracker.getRecentCount();
    int head = Tracker.getRecentHead();

    // Iterate ring buffer in reverse order (newest first)
    // Head points to next write position, so newest is at (head - 1)
    for (int i = 0; i < count; i++) {
        // Calculate actual index: start from (head - 1) and go backwards
        int idx = (head - 1 - i + MAX_RECENT_DEVICES) % MAX_RECENT_DEVICES;

        JsonObject obj = arr.add<JsonObject>();
        obj["mac"] = formatMac(recent[idx].mac);
        obj["rssi"] = recent[idx].rssi;
        obj["ssid"] = recent[idx].ssid;
        obj["isKnown"] = recent[idx].isKnown;
        obj["isRandom"] = recent[idx].isRandomMac;
        obj["timestamp"] = recent[idx].timestamp;
    }

    String output;
    serializeJson(doc, output);
    sendJson(200, output);
}

void MacSenseWebServer::handleApiActions() {
    JsonDocument doc;
    JsonArray arr = doc.to<JsonArray>();

    for (int i = 0; i < Actions.getActionCount(); i++) {
        ActionDef* action = Actions.getActionByIndex(i);
        if (!action) continue;

        JsonObject obj = arr.add<JsonObject>();
        obj["id"] = action->id;
        obj["type"] = (int)action->type;
        obj["name"] = action->name;
        obj["param1"] = action->param1;
        obj["param2"] = action->param2;
        obj["param3"] = action->param3;
        obj["enabled"] = action->enabled;
    }

    String output;
    serializeJson(doc, output);
    sendJson(200, output);
}

void MacSenseWebServer::handleApiAction() {
    if (_server.method() == HTTP_POST) {
        if (!_server.hasArg("plain")) {
            sendError(400, "Missing body");
            return;
        }

        JsonDocument doc;
        DeserializationError error = deserializeJson(doc, _server.arg("plain"));
        if (error) {
            sendError(400, "Invalid JSON");
            return;
        }

        ActionDef action;
        action.id = doc["id"] | 0;
        action.type = (ActionType)(doc["type"] | 0);
        strncpy(action.name, doc["name"] | "Action", sizeof(action.name) - 1);
        strncpy(action.param1, doc["param1"] | "", sizeof(action.param1) - 1);
        strncpy(action.param2, doc["param2"] | "", sizeof(action.param2) - 1);
        action.param3 = doc["param3"] | 0;
        action.enabled = doc["enabled"] | true;

        if (action.id > 0) {
            Actions.updateAction(action.id, action);
        } else {
            Actions.addAction(action);
        }
        Actions.save();

        sendJson(200, "{\"ok\":true}");
    } else {
        if (!_server.hasArg("id")) {
            sendError(400, "Missing id parameter");
            return;
        }

        uint8_t id = _server.arg("id").toInt();
        ActionDef* action = Actions.getAction(id);

        if (!action) {
            sendError(404, "Action not found");
            return;
        }

        JsonDocument doc;
        doc["id"] = action->id;
        doc["type"] = (int)action->type;
        doc["name"] = action->name;
        doc["param1"] = action->param1;
        doc["param2"] = action->param2;
        doc["param3"] = action->param3;
        doc["enabled"] = action->enabled;

        String output;
        serializeJson(doc, output);
        sendJson(200, output);
    }
}

void MacSenseWebServer::handleApiDeleteAction() {
    if (!_server.hasArg("id")) {
        sendError(400, "Missing id parameter");
        return;
    }

    uint8_t id = _server.arg("id").toInt();
    if (Actions.removeAction(id)) {
        Actions.save();
        sendJson(200, "{\"ok\":true}");
    } else {
        sendError(404, "Action not found");
    }
}

void MacSenseWebServer::handleApiExecuteAction() {
    if (!_server.hasArg("id")) {
        sendError(400, "Missing id parameter");
        return;
    }

    uint8_t id = _server.arg("id").toInt();
    Actions.executeAction(id);
    sendJson(200, "{\"ok\":true}");
}

void MacSenseWebServer::handleApiLearningStart() {
    uint32_t duration = LEARNING_MODE_DURATION;
    if (_server.hasArg("duration")) {
        duration = _server.arg("duration").toInt() * 1000;
    }
    Tracker.startLearning(duration);
    sendJson(200, "{\"ok\":true}");
}

void MacSenseWebServer::handleApiLearningStop() {
    Tracker.stopLearning();
    sendJson(200, "{\"ok\":true}");
}

void MacSenseWebServer::handleApiConfig() {
    if (_server.method() == HTTP_POST) {
        // Save config (implement as needed)
        sendJson(200, "{\"ok\":true}");
    } else {
        JsonDocument doc;
        doc["version"] = MACSENSE_VERSION;
        doc["deviceTimeout"] = DEVICE_TIMEOUT;
        doc["cooldownPeriod"] = COOLDOWN_PERIOD;
        doc["rssiThreshold"] = RSSI_THRESHOLD;
        doc["channelHop"] = CHANNEL_HOP_ENABLED;

        String output;
        serializeJson(doc, output);
        sendJson(200, output);
    }
}

void MacSenseWebServer::handleApiReboot() {
    sendJson(200, "{\"ok\":true,\"message\":\"Rebooting...\"}");
    delay(500);
    ESP.restart();
}

void MacSenseWebServer::handleStaticFile(const char* path, const char* contentType) {
    File file = FILESYSTEM.open(path, "r");
    if (!file) {
        sendError(404, "File not found");
        return;
    }

    _server.streamFile(file, contentType);
    file.close();
}

void MacSenseWebServer::sendJson(int code, const String& json) {
    _server.sendHeader("Access-Control-Allow-Origin", "*");
    _server.send(code, "application/json", json);
}

void MacSenseWebServer::sendError(int code, const String& message) {
    String json = "{\"error\":\"" + message + "\"}";
    sendJson(code, json);
}

bool MacSenseWebServer::checkAuth() {
#if WEB_AUTH_ENABLED
    if (!_server.authenticate(WEB_USERNAME, WEB_PASSWORD)) {
        _server.requestAuthentication();
        return false;
    }
#endif
    return true;
}
