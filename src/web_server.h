#ifndef WEB_SERVER_H
#define WEB_SERVER_H

#include <Arduino.h>
#include <ArduinoJson.h>
#include "config.h"
#include "mac_tracker.h"
#include "action_handler.h"

#ifdef PLATFORM_ESP8266
    #include <ESP8266WebServer.h>
    #include <ESP8266WiFi.h>
    #include <LittleFS.h>
    #define WebServer ESP8266WebServer
    #define FILESYSTEM LittleFS
#else
    #include <WebServer.h>
    #include <WiFi.h>
    #include <LittleFS.h>
    #define FILESYSTEM LittleFS
#endif

class MacSenseWebServer {
public:
    MacSenseWebServer(uint16_t port = WEB_SERVER_PORT);

    // Initialize and start server
    bool begin();
    void stop();

    // Must be called in loop()
    void handle();

    // Get server status
    bool isRunning() const;
    String getLocalIP() const;

private:
    WebServer _server;
    bool _running;

    // Route handlers
    void handleRoot();
    void handleNotFound();

    // API endpoints
    void handleApiStatus();
    void handleApiDevices();
    void handleApiDevice();
    void handleApiDeleteDevice();
    void handleApiRecent();
    void handleApiActions();
    void handleApiAction();
    void handleApiDeleteAction();
    void handleApiExecuteAction();
    void handleApiLearningStart();
    void handleApiLearningStop();
    void handleApiConfig();
    void handleApiReboot();

    // Static file serving
    void handleStaticFile(const char* path, const char* contentType);

    // Helpers
    void sendJson(int code, const String& json);
    void sendError(int code, const String& message);
    bool checkAuth();
};

// Global instance
extern MacSenseWebServer WebUI;

#endif // WEB_SERVER_H
