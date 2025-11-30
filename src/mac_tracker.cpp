#include "mac_tracker.h"

// Global instance
MacTracker Tracker;

// Common OUI prefixes (first 3 bytes of MAC)
// This is a small subset - you can expand this
struct OuiEntry {
    uint8_t prefix[3];
    const char* vendor;
};

static const OuiEntry ouiTable[] = {
    {{0x00, 0x1A, 0x11}, "Google"},
    {{0x3C, 0x06, 0x30}, "Apple"},
    {{0xAC, 0xDE, 0x48}, "Apple"},
    {{0x00, 0x17, 0xF2}, "Apple"},
    {{0xF0, 0xDB, 0xF8}, "Apple"},
    {{0x98, 0xD6, 0xBB}, "Apple"},
    {{0xDC, 0xA9, 0x04}, "Apple"},
    {{0x00, 0x1E, 0xC2}, "Apple"},
    {{0x8C, 0x85, 0x90}, "Samsung"},
    {{0x00, 0x15, 0x99}, "Samsung"},
    {{0x84, 0x38, 0x35}, "Samsung"},
    {{0x78, 0x47, 0x1D}, "Samsung"},
    {{0x94, 0x65, 0x2D}, "OnePlus"},
    {{0xC0, 0xEE, 0xFB}, "OnePlus"},
    {{0x64, 0xA2, 0xF9}, "OnePlus"},
    {{0x2C, 0xDB, 0x07}, "Huawei"},
    {{0x48, 0x46, 0xFB}, "Huawei"},
    {{0x00, 0x50, 0x56}, "VMware"},
    {{0x00, 0x0C, 0x29}, "VMware"},
    {{0xB8, 0x27, 0xEB}, "Raspberry Pi"},
    {{0xDC, 0xA6, 0x32}, "Raspberry Pi"},
    {{0xE4, 0x5F, 0x01}, "Raspberry Pi"},
    {{0xCC, 0x50, 0xE3}, "Espressif"},
    {{0x24, 0x6F, 0x28}, "Espressif"},
    {{0xAC, 0x67, 0xB2}, "Espressif"},
    {{0x00, 0x00, 0x00}, nullptr}  // End marker
};

MacTracker::MacTracker()
    : _deviceCount(0)
    , _recentHead(0)
    , _recentCount(0)
    , _deviceCallback(nullptr)
    , _unknownCallback(nullptr)
    , _learningCompleteCallback(nullptr)
    , _learningMode(LEARNING_OFF)
    , _learningStartTime(0)
    , _learningDuration(0)
    , _totalDetections(0) {
    memset(_devices, 0, sizeof(_devices));
    memset(_recent, 0, sizeof(_recent));
    memset(&_learningCandidate, 0, sizeof(_learningCandidate));
}

bool MacTracker::begin() {
    DEBUG_PRINTLN("[Tracker] Initializing...");

    // Initialize filesystem
    if (!FILESYSTEM.begin()) {
        DEBUG_PRINTLN("[Tracker] Failed to mount filesystem, formatting...");
        FILESYSTEM.format();
        if (!FILESYSTEM.begin()) {
            DEBUG_PRINTLN("[Tracker] Filesystem failed!");
            return false;
        }
    }

    // Load saved devices
    if (!load()) {
        DEBUG_PRINTLN("[Tracker] No saved data, starting fresh");
    }

    DEBUG_PRINTF("[Tracker] Loaded %d devices\n", _deviceCount);
    return true;
}

bool MacTracker::addDevice(const uint8_t* mac, const char* name, DeviceCategory category) {
    // Check if already exists
    int idx = findDevice(mac);
    if (idx >= 0) {
        // Update existing
        strncpy(_devices[idx].name, name, sizeof(_devices[idx].name) - 1);
        _devices[idx].category = category;
        save();
        return true;
    }

    // Check capacity
    if (_deviceCount >= MAX_KNOWN_DEVICES) {
        DEBUG_PRINTLN("[Tracker] Device list full!");
        return false;
    }

    // Add new device
    DeviceInfo* dev = &_devices[_deviceCount];
    memcpy(dev->mac, mac, 6);
    strncpy(dev->name, name, sizeof(dev->name) - 1);
    dev->name[sizeof(dev->name) - 1] = '\0';
    dev->category = category;
    dev->present = false;
    dev->lastSeen = 0;
    dev->firstSeen = 0;
    dev->lastRssi = 0;
    dev->seenCount = 0;
    dev->actionOnArrive = 0;
    dev->actionOnLeave = 0;
    dev->lastEventTime = 0;

    _deviceCount++;

    DEBUG_PRINTF("[Tracker] Added device: %s (%s)\n", name, formatMac(mac).c_str());
    save();
    return true;
}

bool MacTracker::removeDevice(const uint8_t* mac) {
    int idx = findDevice(mac);
    if (idx < 0) return false;

    // Shift remaining devices
    for (int i = idx; i < _deviceCount - 1; i++) {
        _devices[i] = _devices[i + 1];
    }
    _deviceCount--;

    save();
    return true;
}

bool MacTracker::updateDevice(const uint8_t* mac, const char* name, DeviceCategory category) {
    int idx = findDevice(mac);
    if (idx < 0) return false;

    strncpy(_devices[idx].name, name, sizeof(_devices[idx].name) - 1);
    _devices[idx].category = category;

    save();
    return true;
}

DeviceInfo* MacTracker::getDevice(const uint8_t* mac) {
    int idx = findDevice(mac);
    return (idx >= 0) ? &_devices[idx] : nullptr;
}

DeviceInfo* MacTracker::getDeviceByIndex(int index) {
    if (index < 0 || index >= _deviceCount) return nullptr;
    return &_devices[index];
}

int MacTracker::getDeviceCount() const {
    return _deviceCount;
}

void MacTracker::setDeviceActions(const uint8_t* mac, uint8_t onArrive, uint8_t onLeave) {
    DeviceInfo* dev = getDevice(mac);
    if (dev) {
        dev->actionOnArrive = onArrive;
        dev->actionOnLeave = onLeave;
        save();
    }
}

void MacTracker::processProbe(const ProbeRequestInfo* info) {
    _totalDetections++;

    // Skip randomized MACs by default (they're not useful for tracking)
    // Uncomment if you want to see them in recent list anyway
    // if (info->isRandomMac) return;

    // Find or learn device
    int idx = findDevice(info->srcMac);

    if (idx >= 0) {
        // Known device
        DeviceInfo* dev = &_devices[idx];
        bool wasPresent = dev->present;
        uint32_t now = millis();

        dev->present = true;
        dev->lastSeen = now;
        dev->lastRssi = info->rssi;
        dev->seenCount++;

        if (dev->firstSeen == 0) {
            dev->firstSeen = now;
        }

        // Check if this is an "arrival" event
        if (!wasPresent && !isInCooldown(dev)) {
            dev->lastEventTime = now;
            DEBUG_PRINTF("[Tracker] Device arrived: %s (RSSI: %d)\n",
                        dev->name, info->rssi);

            if (_deviceCallback) {
                _deviceCallback(dev, EVENT_DEVICE_ARRIVED);
            }
        }

        addRecentDetection(info, true);

    } else {
        // Unknown device
        addRecentDetection(info, false);

        // Learning mode handling
        if (_learningMode != LEARNING_OFF && !info->isRandomMac) {
            if (_learningMode == LEARNING_ALL) {
                // Original behavior: add all detected devices
                char name[32];
                String vendor = getVendor(info->srcMac);
                if (vendor.length() > 0) {
                    snprintf(name, sizeof(name), "%s_%02X%02X",
                            vendor.c_str(), info->srcMac[4], info->srcMac[5]);
                } else {
                    snprintf(name, sizeof(name), "Device_%02X%02X%02X",
                            info->srcMac[3], info->srcMac[4], info->srcMac[5]);
                }
                addDevice(info->srcMac, name, CATEGORY_UNKNOWN);
                DEBUG_PRINTF("[Tracker] Learned new device: %s\n", name);
            }
            else if (_learningMode == LEARNING_STRONGEST) {
                // New behavior: track only the strongest signal device
                if (!_learningCandidate.valid || info->rssi > _learningCandidate.peakRssi) {
                    memcpy(_learningCandidate.mac, info->srcMac, 6);
                    _learningCandidate.peakRssi = info->rssi;
                    _learningCandidate.valid = true;

                    String vendor = getVendor(info->srcMac);
                    strncpy(_learningCandidate.vendor, vendor.c_str(),
                            sizeof(_learningCandidate.vendor) - 1);

                    DEBUG_PRINTF("[Tracker] New strongest candidate: %s (RSSI: %d)\n",
                                formatMac(info->srcMac).c_str(), info->rssi);
                }
            }
        }

        // Notify about unknown device (only non-random MACs)
        if (_unknownCallback && !info->isRandomMac) {
            _unknownCallback(info);
        }
    }
}

void MacTracker::updatePresence() {
    uint32_t now = millis();

    for (int i = 0; i < _deviceCount; i++) {
        DeviceInfo* dev = &_devices[i];

        if (dev->present && dev->lastSeen > 0) {
            // Check if device timed out
            // Note: uint32_t subtraction handles millis() overflow correctly
            if ((now - dev->lastSeen) > DEVICE_TIMEOUT) {
                dev->present = false;

                if (!isInCooldown(dev)) {
                    dev->lastEventTime = now;
                    DEBUG_PRINTF("[Tracker] Device left: %s\n", dev->name);

                    if (_deviceCallback) {
                        _deviceCallback(dev, EVENT_DEVICE_LEFT);
                    }
                }
            }
        }
    }

    // Check learning mode timeout
    // Note: uint32_t subtraction handles millis() overflow correctly
    if (_learningMode != LEARNING_OFF && (now - _learningStartTime) >= _learningDuration) {
        stopLearning();
    }
}

const RecentDetection* MacTracker::getRecentDetections() const {
    return _recent;
}

int MacTracker::getRecentCount() const {
    return _recentCount;
}

int MacTracker::getRecentHead() const {
    return _recentHead;
}

void MacTracker::clearRecent() {
    _recentHead = 0;
    _recentCount = 0;
    memset(_recent, 0, sizeof(_recent));
}

void MacTracker::onDeviceEvent(DeviceEventCallback callback) {
    _deviceCallback = callback;
}

void MacTracker::onUnknownDevice(UnknownDeviceCallback callback) {
    _unknownCallback = callback;
}

void MacTracker::onLearningComplete(LearningCompleteCallback callback) {
    _learningCompleteCallback = callback;
}

void MacTracker::startLearning(uint32_t duration, LearningMode mode) {
    _learningMode = mode;
    _learningStartTime = millis();
    _learningDuration = duration;

    // Reset candidate for strongest mode
    memset(&_learningCandidate, 0, sizeof(_learningCandidate));
    _learningCandidate.peakRssi = -127;  // Start with minimum possible RSSI
    _learningCandidate.valid = false;

    DEBUG_PRINTF("[Tracker] Learning mode started (%s) for %lu ms\n",
                mode == LEARNING_ALL ? "all devices" : "strongest only", duration);
}

void MacTracker::stopLearning() {
    if (_learningMode == LEARNING_OFF) return;

    LearningMode prevMode = _learningMode;
    _learningMode = LEARNING_OFF;

    // If we were in STRONGEST mode, now add the strongest device found
    if (prevMode == LEARNING_STRONGEST && _learningCandidate.valid) {
        // Check if already known
        if (findDevice(_learningCandidate.mac) < 0) {
            char name[32];
            if (strlen(_learningCandidate.vendor) > 0) {
                snprintf(name, sizeof(name), "%s_%02X%02X",
                        _learningCandidate.vendor,
                        _learningCandidate.mac[4],
                        _learningCandidate.mac[5]);
            } else {
                snprintf(name, sizeof(name), "Device_%02X%02X%02X",
                        _learningCandidate.mac[3],
                        _learningCandidate.mac[4],
                        _learningCandidate.mac[5]);
            }

            addDevice(_learningCandidate.mac, name, CATEGORY_FAMILY);

            DEBUG_PRINTF("[Tracker] Learned strongest device: %s (%s, peak RSSI: %d)\n",
                        name, formatMac(_learningCandidate.mac).c_str(),
                        _learningCandidate.peakRssi);

            // Notify callback
            if (_learningCompleteCallback) {
                _learningCompleteCallback(_learningCandidate.mac, name, true);
            }
        } else {
            DEBUG_PRINTLN("[Tracker] Strongest device already known, skipping");
            if (_learningCompleteCallback) {
                _learningCompleteCallback(_learningCandidate.mac, "Already known", false);
            }
        }
    } else if (prevMode == LEARNING_STRONGEST && !_learningCandidate.valid) {
        DEBUG_PRINTLN("[Tracker] No devices detected during learning");
        if (_learningCompleteCallback) {
            _learningCompleteCallback(nullptr, "No device found", false);
        }
    }

    save();
    DEBUG_PRINTLN("[Tracker] Learning mode stopped");
}

bool MacTracker::isLearning() const {
    return _learningMode != LEARNING_OFF;
}

LearningMode MacTracker::getLearningMode() const {
    return _learningMode;
}

uint32_t MacTracker::getLearningTimeLeft() const {
    if (_learningMode == LEARNING_OFF) return 0;
    uint32_t elapsed = millis() - _learningStartTime;
    return (elapsed >= _learningDuration) ? 0 : (_learningDuration - elapsed);
}

const LearningCandidate* MacTracker::getLearningCandidate() const {
    return &_learningCandidate;
}

bool MacTracker::save() {
    File file = FILESYSTEM.open("/devices.json", "w");
    if (!file) {
        DEBUG_PRINTLN("[Tracker] Failed to open file for writing");
        return false;
    }

    JsonDocument doc;
    JsonArray arr = doc.to<JsonArray>();

    for (int i = 0; i < _deviceCount; i++) {
        JsonObject obj = arr.add<JsonObject>();
        obj["mac"] = formatMac(_devices[i].mac);
        obj["name"] = _devices[i].name;
        obj["category"] = (int)_devices[i].category;
        obj["firstSeen"] = _devices[i].firstSeen;
        obj["seenCount"] = _devices[i].seenCount;
        obj["actionArrive"] = _devices[i].actionOnArrive;
        obj["actionLeave"] = _devices[i].actionOnLeave;
    }

    serializeJson(doc, file);
    file.close();

    DEBUG_PRINTF("[Tracker] Saved %d devices\n", _deviceCount);
    return true;
}

bool MacTracker::load() {
    File file = FILESYSTEM.open("/devices.json", "r");
    if (!file) {
        DEBUG_PRINTLN("[Tracker] No saved devices file");
        return false;
    }

    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, file);
    file.close();

    if (error) {
        DEBUG_PRINTF("[Tracker] JSON parse error: %s\n", error.c_str());
        return false;
    }

    JsonArray arr = doc.as<JsonArray>();
    _deviceCount = 0;

    for (JsonObject obj : arr) {
        if (_deviceCount >= MAX_KNOWN_DEVICES) break;

        String macStr = obj["mac"].as<String>();
        parseMac(macStr, _devices[_deviceCount].mac);

        strncpy(_devices[_deviceCount].name,
                obj["name"] | "Unknown",
                sizeof(_devices[_deviceCount].name) - 1);

        _devices[_deviceCount].category = (DeviceCategory)(obj["category"] | 0);
        _devices[_deviceCount].firstSeen = obj["firstSeen"] | 0;
        _devices[_deviceCount].seenCount = obj["seenCount"] | 0;
        _devices[_deviceCount].actionOnArrive = obj["actionArrive"] | 0;
        _devices[_deviceCount].actionOnLeave = obj["actionLeave"] | 0;
        _devices[_deviceCount].present = false;
        _devices[_deviceCount].lastSeen = 0;
        _devices[_deviceCount].lastRssi = 0;
        _devices[_deviceCount].lastEventTime = 0;

        _deviceCount++;
    }

    return true;
}

bool MacTracker::exportJson(String& output) {
    JsonDocument doc;
    JsonArray arr = doc.to<JsonArray>();

    for (int i = 0; i < _deviceCount; i++) {
        JsonObject obj = arr.add<JsonObject>();
        obj["mac"] = formatMac(_devices[i].mac);
        obj["name"] = _devices[i].name;
        obj["category"] = (int)_devices[i].category;
        obj["present"] = _devices[i].present;
        obj["lastRssi"] = _devices[i].lastRssi;
        obj["seenCount"] = _devices[i].seenCount;
        obj["vendor"] = getVendor(_devices[i].mac);
    }

    serializeJson(doc, output);
    return true;
}

bool MacTracker::importJson(const String& input) {
    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, input);

    if (error) {
        return false;
    }

    JsonArray arr = doc.as<JsonArray>();

    for (JsonObject obj : arr) {
        uint8_t mac[6];
        String macStr = obj["mac"].as<String>();
        parseMac(macStr, mac);

        addDevice(mac,
                  obj["name"] | "Imported",
                  (DeviceCategory)(obj["category"] | 0));
    }

    return true;
}

uint32_t MacTracker::getTotalDetections() const {
    return _totalDetections;
}

int MacTracker::getPresentCount() const {
    int count = 0;
    for (int i = 0; i < _deviceCount; i++) {
        if (_devices[i].present) count++;
    }
    return count;
}

int MacTracker::getKnownPresentCount() const {
    int count = 0;
    for (int i = 0; i < _deviceCount; i++) {
        if (_devices[i].present && _devices[i].category != CATEGORY_UNKNOWN) {
            count++;
        }
    }
    return count;
}

String MacTracker::getVendor(const uint8_t* mac) {
    for (int i = 0; ouiTable[i].vendor != nullptr; i++) {
        if (mac[0] == ouiTable[i].prefix[0] &&
            mac[1] == ouiTable[i].prefix[1] &&
            mac[2] == ouiTable[i].prefix[2]) {
            return String(ouiTable[i].vendor);
        }
    }
    return "";
}

void MacTracker::addRecentDetection(const ProbeRequestInfo* info, bool isKnown) {
    RecentDetection* det = &_recent[_recentHead];

    memcpy(det->mac, info->srcMac, 6);
    det->rssi = info->rssi;
    det->timestamp = info->timestamp;
    det->isKnown = isKnown;
    det->isRandomMac = info->isRandomMac;
    strncpy(det->ssid, info->ssid, sizeof(det->ssid) - 1);
    det->ssid[sizeof(det->ssid) - 1] = '\0';

    _recentHead = (_recentHead + 1) % MAX_RECENT_DEVICES;
    if (_recentCount < MAX_RECENT_DEVICES) {
        _recentCount++;
    }
}

int MacTracker::findDevice(const uint8_t* mac) {
    for (int i = 0; i < _deviceCount; i++) {
        if (memcmp(_devices[i].mac, mac, 6) == 0) {
            return i;
        }
    }
    return -1;
}

bool MacTracker::isInCooldown(DeviceInfo* device) {
    if (device->lastEventTime == 0) return false;
    // Note: uint32_t subtraction handles millis() overflow correctly
    return (millis() - device->lastEventTime) < COOLDOWN_PERIOD;
}
