#ifndef ACTION_HANDLER_H
#define ACTION_HANDLER_H

#include <Arduino.h>
#include <ArduinoJson.h>
#include "config.h"
#include "mac_tracker.h"

#if MQTT_ENABLED
    #include <PubSubClient.h>
#endif

#ifdef PLATFORM_ESP8266
    #include <ESP8266HTTPClient.h>
    #include <ESP8266WiFi.h>
#else
    #include <HTTPClient.h>
    #include <WiFi.h>
#endif

// Action definition
struct ActionDef {
    uint8_t id;
    ActionType type;
    char name[24];
    char param1[64];    // URL, topic, pin number, etc.
    char param2[32];    // Payload, message, etc.
    uint16_t param3;    // Duration, pin state, etc.
    bool enabled;
};

#define MAX_ACTIONS 16

class ActionHandler {
public:
    ActionHandler();

    // Initialize
    bool begin();

    // Action management
    bool addAction(const ActionDef& action);
    bool updateAction(uint8_t id, const ActionDef& action);
    bool removeAction(uint8_t id);
    ActionDef* getAction(uint8_t id);
    ActionDef* getActionByIndex(int index);
    int getActionCount() const;

    // Execute actions
    void executeAction(uint8_t actionId);
    void executeAction(const ActionDef* action);

    // Built-in actions
    void gpioOn(uint8_t pin);
    void gpioOff(uint8_t pin);
    void gpioPulse(uint8_t pin, uint16_t durationMs);
    void playBuzzer(uint16_t frequency, uint16_t durationMs);
    void httpGet(const char* url);
    void httpPost(const char* url, const char* payload);
    void mqttPublish(const char* topic, const char* payload);

    // Persistence
    bool save();
    bool load();

    // Status
    String getLastError() const;
    uint32_t getExecutionCount() const;

#if MQTT_ENABLED
    // MQTT connection
    void mqttLoop();
    bool mqttConnect();
    bool isMqttConnected() const;
#endif

private:
    ActionDef _actions[MAX_ACTIONS];
    int _actionCount;
    String _lastError;
    uint32_t _executionCount;

#if MQTT_ENABLED
    WiFiClient _wifiClient;
    PubSubClient _mqttClient;
    uint32_t _lastMqttAttempt;
#endif

    int findAction(uint8_t id);
    uint8_t getNextId();
};

// Global instance
extern ActionHandler Actions;

#endif // ACTION_HANDLER_H
