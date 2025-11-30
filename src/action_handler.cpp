#include "action_handler.h"

#ifdef PLATFORM_ESP8266
    #include <LittleFS.h>
    #define FILESYSTEM LittleFS
#else
    #include <LittleFS.h>
    #define FILESYSTEM LittleFS
#endif

// Global instance
ActionHandler Actions;

ActionHandler::ActionHandler()
    : _actionCount(0)
    , _executionCount(0)
#if MQTT_ENABLED
    , _mqttClient(_wifiClient)
    , _lastMqttAttempt(0)
#endif
{
    memset(_actions, 0, sizeof(_actions));
}

bool ActionHandler::begin() {
    DEBUG_PRINTLN("[Actions] Initializing...");

    // Setup default pins
    pinMode(PIN_RELAY, OUTPUT);
    digitalWrite(PIN_RELAY, LOW);

    pinMode(PIN_BUZZER, OUTPUT);
    digitalWrite(PIN_BUZZER, LOW);

#if MQTT_ENABLED
    _mqttClient.setServer(MQTT_SERVER, MQTT_PORT);
#endif

    // Load saved actions
    if (!load()) {
        DEBUG_PRINTLN("[Actions] No saved actions, creating defaults");

        // Create default actions with proper string initialization
        // (avoid dangling pointers from String().c_str())
        char pinStr[8];
        snprintf(pinStr, sizeof(pinStr), "%d", PIN_RELAY);

        ActionDef action;
        memset(&action, 0, sizeof(action));

        // Relay ON
        action.id = 1;
        action.type = ACTION_GPIO_ON;
        strncpy(action.name, "Relay ON", sizeof(action.name) - 1);
        strncpy(action.param1, pinStr, sizeof(action.param1) - 1);
        action.enabled = true;
        addAction(action);

        // Relay OFF
        action.id = 2;
        action.type = ACTION_GPIO_OFF;
        strncpy(action.name, "Relay OFF", sizeof(action.name) - 1);
        addAction(action);

        // Relay Pulse
        action.id = 3;
        action.type = ACTION_GPIO_PULSE;
        strncpy(action.name, "Relay Pulse", sizeof(action.name) - 1);
        action.param3 = 1000;
        addAction(action);

        // Buzzer actions
        action.id = 4;
        action.type = ACTION_BUZZER;
        strncpy(action.name, "Short Beep", sizeof(action.name) - 1);
        strncpy(action.param1, "1000", sizeof(action.param1) - 1);
        action.param3 = 200;
        addAction(action);

        action.id = 5;
        strncpy(action.name, "Alert Sound", sizeof(action.name) - 1);
        strncpy(action.param1, "2000", sizeof(action.param1) - 1);
        action.param3 = 500;
        addAction(action);

        action.id = 6;
        strncpy(action.name, "Dog Bark", sizeof(action.name) - 1);
        strncpy(action.param1, "400", sizeof(action.param1) - 1);
        action.param3 = 300;
        addAction(action);

        save();
    }

    DEBUG_PRINTF("[Actions] Loaded %d actions\n", _actionCount);
    return true;
}

bool ActionHandler::addAction(const ActionDef& action) {
    if (_actionCount >= MAX_ACTIONS) {
        _lastError = "Action list full";
        return false;
    }

    _actions[_actionCount] = action;
    if (_actions[_actionCount].id == 0) {
        _actions[_actionCount].id = getNextId();
    }
    _actionCount++;

    DEBUG_PRINTF("[Actions] Added action: %s (id=%d)\n", action.name, _actions[_actionCount-1].id);
    return true;
}

bool ActionHandler::updateAction(uint8_t id, const ActionDef& action) {
    int idx = findAction(id);
    if (idx < 0) {
        _lastError = "Action not found";
        return false;
    }

    _actions[idx] = action;
    _actions[idx].id = id;
    return true;
}

bool ActionHandler::removeAction(uint8_t id) {
    int idx = findAction(id);
    if (idx < 0) return false;

    for (int i = idx; i < _actionCount - 1; i++) {
        _actions[i] = _actions[i + 1];
    }
    _actionCount--;
    return true;
}

ActionDef* ActionHandler::getAction(uint8_t id) {
    int idx = findAction(id);
    return (idx >= 0) ? &_actions[idx] : nullptr;
}

ActionDef* ActionHandler::getActionByIndex(int index) {
    if (index < 0 || index >= _actionCount) return nullptr;
    return &_actions[index];
}

int ActionHandler::getActionCount() const {
    return _actionCount;
}

void ActionHandler::executeAction(uint8_t actionId) {
    ActionDef* action = getAction(actionId);
    if (action && action->enabled) {
        executeAction(action);
    }
}

void ActionHandler::executeAction(const ActionDef* action) {
    if (!action || !action->enabled) return;

    _executionCount++;
    DEBUG_PRINTF("[Actions] Executing: %s (type=%d)\n", action->name, action->type);

    switch (action->type) {
        case ACTION_GPIO_ON:
            gpioOn(atoi(action->param1));
            break;

        case ACTION_GPIO_OFF:
            gpioOff(atoi(action->param1));
            break;

        case ACTION_GPIO_PULSE:
            gpioPulse(atoi(action->param1), action->param3);
            break;

        case ACTION_BUZZER:
            playBuzzer(atoi(action->param1), action->param3);
            break;

        case ACTION_HTTP_GET:
            httpGet(action->param1);
            break;

        case ACTION_HTTP_POST:
            httpPost(action->param1, action->param2);
            break;

        case ACTION_MQTT_PUBLISH:
            mqttPublish(action->param1, action->param2);
            break;

        default:
            DEBUG_PRINTLN("[Actions] Unknown action type");
            break;
    }
}

void ActionHandler::gpioOn(uint8_t pin) {
    pinMode(pin, OUTPUT);
    digitalWrite(pin, HIGH);
    DEBUG_PRINTF("[Actions] GPIO %d ON\n", pin);
}

void ActionHandler::gpioOff(uint8_t pin) {
    pinMode(pin, OUTPUT);
    digitalWrite(pin, LOW);
    DEBUG_PRINTF("[Actions] GPIO %d OFF\n", pin);
}

void ActionHandler::gpioPulse(uint8_t pin, uint16_t durationMs) {
    pinMode(pin, OUTPUT);
    digitalWrite(pin, HIGH);
    delay(durationMs);
    digitalWrite(pin, LOW);
    DEBUG_PRINTF("[Actions] GPIO %d pulsed for %d ms\n", pin, durationMs);
}

void ActionHandler::playBuzzer(uint16_t frequency, uint16_t durationMs) {
#ifdef PLATFORM_ESP8266
    tone(PIN_BUZZER, frequency, durationMs);
#else
    // ESP32 uses ledcWrite for tone generation
    ledcSetup(0, frequency, 8);
    ledcAttachPin(PIN_BUZZER, 0);
    ledcWrite(0, 128);
    delay(durationMs);
    ledcWrite(0, 0);
    ledcDetachPin(PIN_BUZZER);
#endif
    DEBUG_PRINTF("[Actions] Buzzer: %d Hz for %d ms\n", frequency, durationMs);
}

void ActionHandler::httpGet(const char* url) {
    if (!url || strlen(url) == 0) return;

    HTTPClient http;
    WiFiClient client;

    DEBUG_PRINTF("[Actions] HTTP GET: %s\n", url);

    http.begin(client, url);
    int httpCode = http.GET();

    if (httpCode > 0) {
        DEBUG_PRINTF("[Actions] HTTP response: %d\n", httpCode);
    } else {
        _lastError = "HTTP GET failed: " + http.errorToString(httpCode);
        DEBUG_PRINTLN(_lastError);
    }

    http.end();
}

void ActionHandler::httpPost(const char* url, const char* payload) {
    if (!url || strlen(url) == 0) return;

    HTTPClient http;
    WiFiClient client;

    DEBUG_PRINTF("[Actions] HTTP POST: %s\n", url);

    http.begin(client, url);
    http.addHeader("Content-Type", "application/json");

    int httpCode = http.POST(payload ? payload : "");

    if (httpCode > 0) {
        DEBUG_PRINTF("[Actions] HTTP response: %d\n", httpCode);
    } else {
        _lastError = "HTTP POST failed: " + http.errorToString(httpCode);
        DEBUG_PRINTLN(_lastError);
    }

    http.end();
}

void ActionHandler::mqttPublish(const char* topic, const char* payload) {
#if MQTT_ENABLED
    if (!_mqttClient.connected()) {
        if (!mqttConnect()) {
            _lastError = "MQTT not connected";
            return;
        }
    }

    String fullTopic = String(MQTT_TOPIC_PREFIX) + "/" + topic;
    _mqttClient.publish(fullTopic.c_str(), payload ? payload : "");
    DEBUG_PRINTF("[Actions] MQTT publish: %s = %s\n", fullTopic.c_str(), payload);
#else
    DEBUG_PRINTLN("[Actions] MQTT disabled");
#endif
}

#if MQTT_ENABLED
void ActionHandler::mqttLoop() {
    if (_mqttClient.connected()) {
        _mqttClient.loop();
    } else if (millis() - _lastMqttAttempt > 30000) {
        mqttConnect();
    }
}

bool ActionHandler::mqttConnect() {
    _lastMqttAttempt = millis();

    DEBUG_PRINTLN("[Actions] Connecting to MQTT...");

    bool connected;
    if (strlen(MQTT_USER) > 0) {
        connected = _mqttClient.connect(MQTT_CLIENT_ID, MQTT_USER, MQTT_PASSWORD);
    } else {
        connected = _mqttClient.connect(MQTT_CLIENT_ID);
    }

    if (connected) {
        DEBUG_PRINTLN("[Actions] MQTT connected");

        // Publish online status
        String statusTopic = String(MQTT_TOPIC_PREFIX) + "/status";
        _mqttClient.publish(statusTopic.c_str(), "online", true);
    } else {
        DEBUG_PRINTF("[Actions] MQTT failed, rc=%d\n", _mqttClient.state());
    }

    return connected;
}

bool ActionHandler::isMqttConnected() const {
    return _mqttClient.connected();
}
#endif

bool ActionHandler::save() {
    File file = FILESYSTEM.open("/actions.json", "w");
    if (!file) {
        _lastError = "Failed to open actions file";
        return false;
    }

    JsonDocument doc;
    JsonArray arr = doc.to<JsonArray>();

    for (int i = 0; i < _actionCount; i++) {
        JsonObject obj = arr.add<JsonObject>();
        obj["id"] = _actions[i].id;
        obj["type"] = (int)_actions[i].type;
        obj["name"] = _actions[i].name;
        obj["param1"] = _actions[i].param1;
        obj["param2"] = _actions[i].param2;
        obj["param3"] = _actions[i].param3;
        obj["enabled"] = _actions[i].enabled;
    }

    serializeJson(doc, file);
    file.close();
    return true;
}

bool ActionHandler::load() {
    File file = FILESYSTEM.open("/actions.json", "r");
    if (!file) return false;

    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, file);
    file.close();

    if (error) {
        _lastError = "JSON parse error";
        return false;
    }

    JsonArray arr = doc.as<JsonArray>();
    _actionCount = 0;

    for (JsonObject obj : arr) {
        if (_actionCount >= MAX_ACTIONS) break;

        _actions[_actionCount].id = obj["id"] | 0;
        _actions[_actionCount].type = (ActionType)(obj["type"] | 0);
        strncpy(_actions[_actionCount].name, obj["name"] | "Action",
                sizeof(_actions[_actionCount].name) - 1);
        strncpy(_actions[_actionCount].param1, obj["param1"] | "",
                sizeof(_actions[_actionCount].param1) - 1);
        strncpy(_actions[_actionCount].param2, obj["param2"] | "",
                sizeof(_actions[_actionCount].param2) - 1);
        _actions[_actionCount].param3 = obj["param3"] | 0;
        _actions[_actionCount].enabled = obj["enabled"] | true;

        _actionCount++;
    }

    return true;
}

String ActionHandler::getLastError() const {
    return _lastError;
}

uint32_t ActionHandler::getExecutionCount() const {
    return _executionCount;
}

int ActionHandler::findAction(uint8_t id) {
    for (int i = 0; i < _actionCount; i++) {
        if (_actions[i].id == id) return i;
    }
    return -1;
}

uint8_t ActionHandler::getNextId() {
    uint8_t maxId = 0;
    for (int i = 0; i < _actionCount; i++) {
        if (_actions[i].id > maxId) maxId = _actions[i].id;
    }
    return maxId + 1;
}
