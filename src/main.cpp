/*
 * MacSense - WiFi Probe Request Sniffer & Presence Detection
 *
 * This project monitors WiFi probe requests to detect device presence.
 * Use cases:
 * - Home automation (turn on lights when you arrive)
 * - Security alerts (unknown device detected)
 * - Occupancy tracking
 *
 * Hardware: ESP8266 (NodeMCU/Wemos D1 Mini) or ESP32
 *
 * IMPORTANT: This tool is for personal/educational use on your own network.
 * Respect privacy laws in your jurisdiction.
 */

#include <Arduino.h>
#include "config.h"
#include "wifi_sniffer.h"
#include "mac_tracker.h"
#include "action_handler.h"
#include "web_server.h"

#ifdef PLATFORM_ESP8266
    #include <ESP8266WiFi.h>
#else
    #include <WiFi.h>
#endif

// Operating modes
enum OperatingMode {
    MODE_SNIFFING,      // Normal sniffing mode (no WiFi connection)
    MODE_CONNECTED,     // Connected to WiFi (web UI available, limited sniffing)
    MODE_AP             // Access Point mode for setup
};

// Global state
OperatingMode currentMode = MODE_SNIFFING;
bool buttonPressed = false;
uint32_t buttonPressTime = 0;
uint32_t lastPresenceCheck = 0;
uint32_t lastLedBlink = 0;
bool ledState = false;

// Function prototypes
void setupWiFi();
void setupAP();
void handleButton();
void updateLed();
void onProbeRequest(const ProbeRequestInfo* info);
void onDeviceEvent(const DeviceInfo* device, EventType event);
void onUnknownDevice(const ProbeRequestInfo* info);
void onLearningComplete(const uint8_t* mac, const char* name, bool success);
void switchToConnectedMode();
void switchToSniffingMode();

void setup() {
    // Initialize serial
    Serial.begin(115200);
    delay(100);

    Serial.println();
    Serial.println("================================");
    Serial.println("   MacSense v" MACSENSE_VERSION);
    Serial.println("   WiFi Presence Detection");
    Serial.println("================================");
    Serial.println();

    // Initialize pins
    pinMode(PIN_LED, OUTPUT);
    digitalWrite(PIN_LED, LED_OFF);
    pinMode(PIN_BUTTON, INPUT_PULLUP);

    // Initialize components
    DEBUG_PRINTLN("[Main] Initializing tracker...");
    if (!Tracker.begin()) {
        DEBUG_PRINTLN("[Main] Tracker init failed!");
    }

    DEBUG_PRINTLN("[Main] Initializing actions...");
    if (!Actions.begin()) {
        DEBUG_PRINTLN("[Main] Actions init failed!");
    }

    // Register callbacks
    Tracker.onDeviceEvent(onDeviceEvent);
    Tracker.onUnknownDevice(onUnknownDevice);
    Tracker.onLearningComplete(onLearningComplete);
    Sniffer.onProbeRequest(onProbeRequest);

    // Print stored devices
    Serial.printf("[Main] Known devices: %d\n", Tracker.getDeviceCount());
    for (int i = 0; i < Tracker.getDeviceCount(); i++) {
        DeviceInfo* dev = Tracker.getDeviceByIndex(i);
        if (dev) {
            Serial.printf("  - %s (%s)\n", dev->name, formatMac(dev->mac).c_str());
        }
    }

    // Try to connect to WiFi for web UI
    setupWiFi();

    // Start the sniffer only if NOT connected to WiFi
    // (ESP8266/ESP32 cannot use promiscuous mode while connected)
    if (currentMode != MODE_CONNECTED) {
        DEBUG_PRINTLN("[Main] Starting sniffer...");
        if (!Sniffer.begin()) {
            DEBUG_PRINTLN("[Main] Sniffer init failed!");
        }
        Serial.println("[Main] Sniffing active - monitoring probe requests");
    } else {
        Serial.println("[Main] WiFi connected - sniffing disabled");
        Serial.println("[Main] Note: Cannot sniff while connected to WiFi");
        Serial.println("[Main] Disconnect WiFi or use AP mode for sniffing");
    }

    Serial.println();
    Serial.println("[Main] MacSense started!");
    Serial.println("[Main] Press FLASH button for 3s to learn CLOSEST device");
    Serial.println("[Main] (Hold device near sensor during learning)");
    Serial.println();

    // Quick beep to indicate startup
    Actions.playBuzzer(1000, 100);
}

void loop() {
    // Handle button for learning mode
    handleButton();

    // Update LED status
    updateLed();

    // Run sniffer channel hopping
    Sniffer.loop();

    // Periodic presence check (detect devices leaving)
    if (millis() - lastPresenceCheck >= 10000) {
        lastPresenceCheck = millis();
        Tracker.updatePresence();
    }

    // Handle web UI if in connected mode
    if (currentMode == MODE_CONNECTED || currentMode == MODE_AP) {
        WebUI.handle();
    }

#if MQTT_ENABLED
    Actions.mqttLoop();
#endif

    // Small delay to prevent WDT issues
    yield();
}

void setupWiFi() {
    // Check if WiFi credentials are configured
    if (strlen(WIFI_SSID) == 0 || strcmp(WIFI_SSID, "YourSSID") == 0) {
        Serial.println("[WiFi] No credentials configured, starting AP mode");
        setupAP();
        return;
    }

    Serial.printf("[WiFi] Connecting to %s", WIFI_SSID);

    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

    uint32_t startTime = millis();
    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
        Serial.print(".");

        if (millis() - startTime > WIFI_CONNECT_TIMEOUT) {
            Serial.println(" TIMEOUT");
            Serial.println("[WiFi] Starting AP mode as fallback");
            setupAP();
            return;
        }
    }

    Serial.println(" OK");
    Serial.printf("[WiFi] IP: %s\n", WiFi.localIP().toString().c_str());

    // Start web server
    WebUI.begin();
    currentMode = MODE_CONNECTED;

    Serial.printf("[WebUI] Dashboard: http://%s/\n", WiFi.localIP().toString().c_str());
}

void setupAP() {
    Serial.printf("[WiFi] Starting AP: %s\n", AP_SSID);

    WiFi.mode(WIFI_AP);
    WiFi.softAP(AP_SSID, AP_PASSWORD, AP_CHANNEL);

    Serial.printf("[WiFi] AP IP: %s\n", WiFi.softAPIP().toString().c_str());

    // Start web server
    WebUI.begin();
    currentMode = MODE_AP;

    Serial.printf("[WebUI] Dashboard: http://%s/\n", WiFi.softAPIP().toString().c_str());
}

void handleButton() {
    bool currentState = (digitalRead(PIN_BUTTON) == LOW);

    if (currentState && !buttonPressed) {
        // Button just pressed
        buttonPressed = true;
        buttonPressTime = millis();
    }
    else if (!currentState && buttonPressed) {
        // Button released
        buttonPressed = false;
        uint32_t pressDuration = millis() - buttonPressTime;

        if (pressDuration >= 3000) {
            // Long press (3+ seconds) - toggle learning mode
            if (Tracker.isLearning()) {
                Tracker.stopLearning();
                // Feedback handled by onLearningComplete callback
            } else {
                // Start learning mode - captures only the CLOSEST (strongest RSSI) device
                Tracker.startLearning(LEARNING_MODE_DURATION, LEARNING_STRONGEST);
                Serial.println();
                Serial.println("*********************************");
                Serial.println("*  LEARNING MODE - CLOSEST DEVICE");
                Serial.println("*  Hold your device near sensor!");
                Serial.println("*  Press button again to finish");
                Serial.println("*********************************");
                Serial.println();
                Actions.playBuzzer(1500, 200);  // High beep
                delay(100);
                Actions.playBuzzer(1500, 200);  // Double beep
            }
        }
        else if (pressDuration >= 500) {
            // Medium press (0.5-3 seconds) - show status
            Serial.println();
            Serial.println("=== MacSense Status ===");
            Serial.printf("Mode: %s\n",
                currentMode == MODE_SNIFFING ? "Sniffing" :
                currentMode == MODE_CONNECTED ? "Connected" : "AP");
            Serial.printf("Known devices: %d\n", Tracker.getDeviceCount());
            Serial.printf("Present devices: %d\n", Tracker.getPresentCount());
            Serial.printf("Total probes: %lu\n", Sniffer.getProbeCount());
            Serial.printf("Current channel: %d\n", Sniffer.getChannel());
            Serial.printf("Free heap: %d\n", ESP.getFreeHeap());

            if (Tracker.isLearning()) {
                const LearningCandidate* candidate = Tracker.getLearningCandidate();
                Serial.printf("Learning: %lu sec left\n", Tracker.getLearningTimeLeft() / 1000);
                if (candidate->valid) {
                    Serial.printf("Strongest: %s (RSSI: %d)\n",
                                formatMac(candidate->mac).c_str(),
                                candidate->peakRssi);
                } else {
                    Serial.println("Strongest: (none yet)");
                }
            }

            if (currentMode == MODE_CONNECTED) {
                Serial.printf("IP: %s\n", WiFi.localIP().toString().c_str());
            }
            Serial.println("=====================");
            Serial.println();
        }
    }
}

void updateLed() {
    if (Tracker.isLearning()) {
        // Blink rapidly during learning mode
        if (millis() - lastLedBlink >= LEARNING_LED_BLINK_MS) {
            lastLedBlink = millis();
            ledState = !ledState;
            digitalWrite(PIN_LED, ledState ? LED_ON : LED_OFF);
        }
    }
    else if (Tracker.getPresentCount() > 0) {
        // Solid on when devices are present
        digitalWrite(PIN_LED, LED_ON);
    }
    else {
        // Off when no devices
        digitalWrite(PIN_LED, LED_OFF);
    }
}

// Callback when a probe request is captured
void onProbeRequest(const ProbeRequestInfo* info) {
    // Pass to tracker for processing
    Tracker.processProbe(info);

    // Debug output for verbose mode
    DEBUG2_PRINTF("[Probe] %s RSSI:%d CH:%d %s%s\n",
        formatMac(info->srcMac).c_str(),
        info->rssi,
        info->channel,
        info->ssidLen > 0 ? info->ssid : "(broadcast)",
        info->isRandomMac ? " [RANDOM]" : "");
}

// Callback when a known device arrives or leaves
void onDeviceEvent(const DeviceInfo* device, EventType event) {
    if (event == EVENT_DEVICE_ARRIVED) {
        Serial.printf("\n*** %s ARRIVED (RSSI: %d) ***\n\n",
            device->name, device->lastRssi);

        // Execute arrival action if configured
        if (device->actionOnArrive > 0) {
            Actions.executeAction(device->actionOnArrive);
        }

        // Publish to MQTT if enabled
#if MQTT_ENABLED
        String topic = String("device/") + formatMac(device->mac) + "/arrived";
        String payload = "{\"name\":\"" + String(device->name) + "\",\"rssi\":" +
                        String(device->lastRssi) + "}";
        Actions.mqttPublish(topic.c_str(), payload.c_str());
#endif
    }
    else if (event == EVENT_DEVICE_LEFT) {
        Serial.printf("\n*** %s LEFT ***\n\n", device->name);

        // Execute departure action if configured
        if (device->actionOnLeave > 0) {
            Actions.executeAction(device->actionOnLeave);
        }

#if MQTT_ENABLED
        String topic = String("device/") + formatMac(device->mac) + "/left";
        Actions.mqttPublish(topic.c_str(), device->name);
#endif
    }
}

// Callback when learning mode completes
void onLearningComplete(const uint8_t* mac, const char* name, bool success) {
    Serial.println();
    if (success && mac != nullptr) {
        Serial.println("*********************************");
        Serial.println("*  DEVICE LEARNED SUCCESSFULLY!");
        Serial.printf("*  Name: %s\n", name);
        Serial.printf("*  MAC:  %s\n", formatMac(mac).c_str());
        Serial.println("*********************************");

        // Success sound - ascending tones
        Actions.playBuzzer(800, 100);
        delay(50);
        Actions.playBuzzer(1200, 100);
        delay(50);
        Actions.playBuzzer(1600, 200);
    } else {
        Serial.println("*********************************");
        Serial.printf("*  Learning failed: %s\n", name);
        Serial.println("*********************************");

        // Failure sound - descending tone
        Actions.playBuzzer(400, 300);
    }
    Serial.println();
}

// Callback when an unknown device is detected
void onUnknownDevice(const ProbeRequestInfo* info) {
    // Skip if in learning mode (those are being added automatically)
    if (Tracker.isLearning()) return;

    String vendor = Tracker.getVendor(info->srcMac);

    Serial.printf("\n!!! UNKNOWN DEVICE: %s", formatMac(info->srcMac).c_str());
    if (vendor.length() > 0) {
        Serial.printf(" (%s)", vendor.c_str());
    }
    Serial.printf(" RSSI: %d !!!\n\n", info->rssi);

    // Play alert sound for unknown devices (optional)
    // Uncomment to enable:
    // Actions.playBuzzer(400, 300);  // "Dog bark" frequency

#if MQTT_ENABLED
    String topic = "unknown";
    String payload = "{\"mac\":\"" + formatMac(info->srcMac) +
                    "\",\"vendor\":\"" + vendor +
                    "\",\"rssi\":" + String(info->rssi) + "}";
    Actions.mqttPublish(topic.c_str(), payload.c_str());
#endif
}

// Switch modes (for future use with more complex scheduling)
void switchToConnectedMode() {
    if (currentMode == MODE_SNIFFING) {
        Sniffer.stop();
        setupWiFi();
    }
}

void switchToSniffingMode() {
    if (currentMode != MODE_SNIFFING) {
        WebUI.stop();
        WiFi.disconnect();
        Sniffer.begin();
        currentMode = MODE_SNIFFING;
    }
}
