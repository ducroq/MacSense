#ifndef MACSENSE_CONFIG_H
#define MACSENSE_CONFIG_H

// ============================================
// MacSense Configuration
// ============================================

// Load secrets (WiFi credentials, passwords, etc.)
// Copy secrets.h.example to secrets.h and fill in your values
#include "secrets.h"

// WiFi Configuration
#define WIFI_CONNECT_TIMEOUT 20000  // ms before falling back to AP mode

// Access Point Mode (fallback/setup mode)
#define AP_SSID             "MacSense-Setup"
// AP_PASSWORD is defined in secrets.h
#define AP_CHANNEL          1

// Web Server
#define WEB_SERVER_PORT     80
#define WEB_AUTH_ENABLED    false
// WEB_USERNAME and WEB_PASSWORD are defined in secrets.h

// MQTT Configuration (optional)
#define MQTT_ENABLED        false
// MQTT_SERVER, MQTT_PORT, MQTT_USER, MQTT_PASSWORD are defined in secrets.h
#define MQTT_CLIENT_ID      "macsense"
#define MQTT_TOPIC_PREFIX   "macsense"

// Sniffer Configuration
#define SNIFFER_CHANNEL     1       // WiFi channel to sniff (1-13)
#define CHANNEL_HOP_ENABLED true    // Hop through channels
#define CHANNEL_HOP_INTERVAL 500    // ms between channel hops
#define MAX_CHANNEL         13      // Max channel number

// MAC Tracker Configuration
#define MAX_KNOWN_DEVICES   50      // Max known devices to store
#define MAX_RECENT_DEVICES  100     // Max recent detections to keep
#define DEVICE_TIMEOUT      300000  // ms (5 min) - device considered "gone"
#define COOLDOWN_PERIOD     30000   // ms - min time between same device events
#define RSSI_THRESHOLD      -80     // Minimum RSSI to consider (filter weak signals)

// Learning Mode
#define LEARNING_MODE_DURATION  60000   // ms (1 min) default learning period
#define LEARNING_LED_BLINK_MS   200     // LED blink rate during learning

// Hardware Pins
#ifdef PLATFORM_ESP8266
    #define PIN_LED         LED_BUILTIN  // Status LED (inverted on most boards)
    #define PIN_BUTTON      0            // Flash button for learning mode
    #define PIN_RELAY       D1           // GPIO5 - Relay output
    #define PIN_BUZZER      D2           // GPIO4 - Buzzer/speaker
    #define LED_ON          LOW          // ESP8266 LED is active low
    #define LED_OFF         HIGH
#else // ESP32
    #define PIN_LED         2            // Built-in LED
    #define PIN_BUTTON      0            // Boot button
    #define PIN_RELAY       16           // Relay output
    #define PIN_BUZZER      17           // Buzzer/speaker
    #define PIN_DAC         25           // DAC for audio output
    #define LED_ON          HIGH
    #define LED_OFF         LOW
#endif

// Action Types
enum ActionType {
    ACTION_NONE = 0,
    ACTION_GPIO_ON,
    ACTION_GPIO_OFF,
    ACTION_GPIO_PULSE,
    ACTION_HTTP_GET,
    ACTION_HTTP_POST,
    ACTION_MQTT_PUBLISH,
    ACTION_BUZZER,
    ACTION_PLAY_SOUND
};

// Event Types
enum EventType {
    EVENT_DEVICE_ARRIVED = 0,
    EVENT_DEVICE_LEFT,
    EVENT_UNKNOWN_DETECTED,
    EVENT_ANY_DEVICE
};

// Device Categories
enum DeviceCategory {
    CATEGORY_UNKNOWN = 0,
    CATEGORY_FAMILY,
    CATEGORY_FRIEND,
    CATEGORY_GUEST,
    CATEGORY_IGNORED,
    CATEGORY_ALERT
};

// Debug Levels
#ifndef DEBUG_LEVEL
    #define DEBUG_LEVEL 1
#endif

#if DEBUG_LEVEL >= 1
    #define DEBUG_PRINT(x)      Serial.print(x)
    #define DEBUG_PRINTLN(x)    Serial.println(x)
    #define DEBUG_PRINTF(...)   Serial.printf(__VA_ARGS__)
#else
    #define DEBUG_PRINT(x)
    #define DEBUG_PRINTLN(x)
    #define DEBUG_PRINTF(...)
#endif

#if DEBUG_LEVEL >= 2
    #define DEBUG2_PRINT(x)     Serial.print(x)
    #define DEBUG2_PRINTLN(x)   Serial.println(x)
    #define DEBUG2_PRINTF(...)  Serial.printf(__VA_ARGS__)
#else
    #define DEBUG2_PRINT(x)
    #define DEBUG2_PRINTLN(x)
    #define DEBUG2_PRINTF(...)
#endif

#endif // MACSENSE_CONFIG_H
