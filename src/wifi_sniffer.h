#ifndef WIFI_SNIFFER_H
#define WIFI_SNIFFER_H

#include <Arduino.h>
#include "config.h"

#ifdef PLATFORM_ESP8266
    extern "C" {
        #include "user_interface.h"
    }
#else
    #include "esp_wifi.h"
    #include "esp_wifi_types.h"
#endif

// Probe Request Frame structure
struct ProbeRequestInfo {
    uint8_t srcMac[6];      // Source MAC address
    int8_t rssi;            // Signal strength
    uint8_t channel;        // WiFi channel
    char ssid[33];          // Requested SSID (if any)
    uint8_t ssidLen;        // SSID length
    bool isRandomMac;       // Likely randomized MAC
    uint32_t timestamp;     // Detection time
};

// Callback function type
typedef void (*ProbeRequestCallback)(const ProbeRequestInfo* info);

class WiFiSniffer {
public:
    WiFiSniffer();

    // Initialize and start sniffing
    bool begin();
    void stop();

    // Channel control
    void setChannel(uint8_t channel);
    uint8_t getChannel() const;
    void enableChannelHopping(bool enable);
    void hopChannel();

    // Callback registration
    void onProbeRequest(ProbeRequestCallback callback);

    // Statistics
    uint32_t getPacketCount() const;
    uint32_t getProbeCount() const;
    void resetStats();

    // Status
    bool isRunning() const;

    // Must be called from loop() for channel hopping
    void loop();

private:
    bool _running;
    uint8_t _currentChannel;
    bool _channelHopEnabled;
    uint32_t _lastHopTime;
    uint32_t _packetCount;
    uint32_t _probeCount;

    // Static callback for the promiscuous mode
    static void promiscuousCallback(void* buf, wifi_promiscuous_pkt_type_t type);
    static void parseProbeRequest(const uint8_t* frame, int len, int8_t rssi, uint8_t channel);

    // MAC randomization detection
    static bool isRandomizedMac(const uint8_t* mac);
};

// Global sniffer instance
extern WiFiSniffer Sniffer;

// Helper function to format MAC address
String formatMac(const uint8_t* mac);
void parseMac(const String& macStr, uint8_t* mac);

#endif // WIFI_SNIFFER_H
