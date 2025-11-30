#ifndef MAC_TRACKER_H
#define MAC_TRACKER_H

#include <Arduino.h>
#include <ArduinoJson.h>
#include "config.h"
#include "wifi_sniffer.h"

#ifdef PLATFORM_ESP8266
    #include <LittleFS.h>
    #define FILESYSTEM LittleFS
#else
    #include <LittleFS.h>
    #define FILESYSTEM LittleFS
#endif

// Device information structure
struct DeviceInfo {
    uint8_t mac[6];
    char name[32];
    DeviceCategory category;
    bool present;               // Currently detected
    uint32_t lastSeen;          // Timestamp of last detection
    uint32_t firstSeen;         // Timestamp of first detection ever
    int8_t lastRssi;            // Last signal strength
    uint32_t seenCount;         // Total times detected
    uint8_t actionOnArrive;     // Action index for arrival
    uint8_t actionOnLeave;      // Action index for departure

    // Runtime only (not saved)
    uint32_t lastEventTime;     // Last time an event was triggered
};

// Recent detection for history
struct RecentDetection {
    uint8_t mac[6];
    int8_t rssi;
    uint32_t timestamp;
    bool isKnown;
    bool isRandomMac;
    char ssid[33];
};

// Learning mode types
enum LearningMode {
    LEARNING_OFF = 0,
    LEARNING_ALL,           // Learn all devices (original behavior)
    LEARNING_STRONGEST      // Learn only the device with strongest signal
};

// Candidate device during learning (strongest signal tracking)
struct LearningCandidate {
    uint8_t mac[6];
    int8_t peakRssi;
    char vendor[16];
    bool valid;
};

// Callback types
typedef void (*DeviceEventCallback)(const DeviceInfo* device, EventType event);
typedef void (*UnknownDeviceCallback)(const ProbeRequestInfo* info);
typedef void (*LearningCompleteCallback)(const uint8_t* mac, const char* name, bool success);

class MacTracker {
public:
    MacTracker();

    // Initialization
    bool begin();

    // Device management
    bool addDevice(const uint8_t* mac, const char* name, DeviceCategory category);
    bool removeDevice(const uint8_t* mac);
    bool updateDevice(const uint8_t* mac, const char* name, DeviceCategory category);
    DeviceInfo* getDevice(const uint8_t* mac);
    DeviceInfo* getDeviceByIndex(int index);
    int getDeviceCount() const;

    // Actions
    void setDeviceActions(const uint8_t* mac, uint8_t onArrive, uint8_t onLeave);

    // Process incoming probe request
    void processProbe(const ProbeRequestInfo* info);

    // Update presence status (call periodically)
    void updatePresence();

    // Recent detections (ring buffer)
    const RecentDetection* getRecentDetections() const;
    int getRecentCount() const;
    int getRecentHead() const;  // For proper ring buffer iteration
    void clearRecent();

    // Callbacks
    void onDeviceEvent(DeviceEventCallback callback);
    void onUnknownDevice(UnknownDeviceCallback callback);
    void onLearningComplete(LearningCompleteCallback callback);

    // Learning mode
    void startLearning(uint32_t duration = LEARNING_MODE_DURATION, LearningMode mode = LEARNING_STRONGEST);
    void stopLearning();
    bool isLearning() const;
    LearningMode getLearningMode() const;
    uint32_t getLearningTimeLeft() const;
    const LearningCandidate* getLearningCandidate() const;

    // Persistence
    bool save();
    bool load();
    bool exportJson(String& output);
    bool importJson(const String& input);

    // Statistics
    uint32_t getTotalDetections() const;
    int getPresentCount() const;
    int getKnownPresentCount() const;

    // OUI lookup (manufacturer from MAC)
    static String getVendor(const uint8_t* mac);

private:
    DeviceInfo _devices[MAX_KNOWN_DEVICES];
    int _deviceCount;

    RecentDetection _recent[MAX_RECENT_DEVICES];
    int _recentHead;
    int _recentCount;

    DeviceEventCallback _deviceCallback;
    UnknownDeviceCallback _unknownCallback;
    LearningCompleteCallback _learningCompleteCallback;

    LearningMode _learningMode;
    uint32_t _learningStartTime;
    uint32_t _learningDuration;
    LearningCandidate _learningCandidate;

    uint32_t _totalDetections;

    // Add to recent detections ring buffer
    void addRecentDetection(const ProbeRequestInfo* info, bool isKnown);

    // Find device by MAC
    int findDevice(const uint8_t* mac);

    // Check cooldown
    bool isInCooldown(DeviceInfo* device);
};

// Global tracker instance
extern MacTracker Tracker;

#endif // MAC_TRACKER_H
