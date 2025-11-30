#include "wifi_sniffer.h"

// Global instance
WiFiSniffer Sniffer;

// Static callback pointer
static ProbeRequestCallback _probeCallback = nullptr;
static uint8_t _staticCurrentChannel = 1;

// IEEE 802.11 Frame Control field
#define FRAME_TYPE_MGMT     0x00
#define FRAME_SUBTYPE_PROBE_REQ 0x04

// Frame structure for parsing
#pragma pack(push, 1)
struct ieee80211_hdr {
    uint16_t frame_control;
    uint16_t duration;
    uint8_t addr1[6];  // Destination
    uint8_t addr2[6];  // Source (this is what we want)
    uint8_t addr3[6];  // BSSID
    uint16_t seq_ctrl;
};
#pragma pack(pop)

#ifdef PLATFORM_ESP8266
// ESP8266 specific structures
struct RxControl {
    signed rssi:8;
    unsigned rate:4;
    unsigned is_group:1;
    unsigned:1;
    unsigned sig_mode:2;
    unsigned legacy_length:12;
    unsigned damatch0:1;
    unsigned damatch1:1;
    unsigned bssidmatch0:1;
    unsigned bssidmatch1:1;
    unsigned MCS:7;
    unsigned CWB:1;
    unsigned HT_length:16;
    unsigned Smoothing:1;
    unsigned Not_Sounding:1;
    unsigned:1;
    unsigned Aggregation:1;
    unsigned STBC:2;
    unsigned FEC_CODING:1;
    unsigned SGI:1;
    unsigned rxend_state:8;
    unsigned ampdu_cnt:8;
    unsigned channel:4;
    unsigned:12;
};

struct LenSeq {
    uint16_t length;
    uint16_t seq;
    uint8_t address3[6];
};

struct sniffer_buf {
    struct RxControl rx_ctrl;
    uint8_t buf[36];
    uint16_t cnt;
    struct LenSeq lenseq[1];
};

struct sniffer_buf2 {
    struct RxControl rx_ctrl;
    uint8_t buf[112];
    uint16_t cnt;
    uint16_t len;
};

#endif // PLATFORM_ESP8266

WiFiSniffer::WiFiSniffer()
    : _running(false)
    , _currentChannel(SNIFFER_CHANNEL)
    , _channelHopEnabled(CHANNEL_HOP_ENABLED)
    , _lastHopTime(0)
    , _packetCount(0)
    , _probeCount(0) {
}

bool WiFiSniffer::begin() {
    DEBUG_PRINTLN("[Sniffer] Starting WiFi sniffer...");

#ifdef PLATFORM_ESP8266
    wifi_set_opmode(STATION_MODE);
    wifi_promiscuous_enable(0);
    wifi_set_promiscuous_rx_cb([](uint8_t* buf, uint16_t len) {
        // ESP8266 callback wrapper
        if (len == 12) {
            // RxControl only, no data
            return;
        }

        struct sniffer_buf* sniffer = (struct sniffer_buf*)buf;
        int8_t rssi = sniffer->rx_ctrl.rssi;
        uint8_t channel = sniffer->rx_ctrl.channel;

        // Parse the frame
        parseProbeRequest(sniffer->buf, 36, rssi, channel);
    });
    wifi_set_channel(_currentChannel);
    wifi_promiscuous_enable(1);

#else // ESP32
    // Disconnect from any WiFi
    WiFi.disconnect();
    WiFi.mode(WIFI_STA);

    // Initialize WiFi in promiscuous mode
    esp_wifi_set_promiscuous(false);
    esp_wifi_stop();
    esp_wifi_deinit();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    esp_wifi_init(&cfg);
    esp_wifi_set_storage(WIFI_STORAGE_RAM);
    esp_wifi_set_mode(WIFI_MODE_STA);
    esp_wifi_start();

    // Set promiscuous filter for management frames only
    wifi_promiscuous_filter_t filter;
    filter.filter_mask = WIFI_PROMIS_FILTER_MASK_MGMT;
    esp_wifi_set_promiscuous_filter(&filter);

    // Register callback and enable
    esp_wifi_set_promiscuous_rx_cb(&WiFiSniffer::promiscuousCallback);
    esp_wifi_set_promiscuous(true);
    esp_wifi_set_channel(_currentChannel, WIFI_SECOND_CHAN_NONE);
#endif

    _staticCurrentChannel = _currentChannel;
    _running = true;
    _lastHopTime = millis();

    DEBUG_PRINTF("[Sniffer] Started on channel %d\n", _currentChannel);
    return true;
}

void WiFiSniffer::stop() {
    if (!_running) return;

    DEBUG_PRINTLN("[Sniffer] Stopping...");

#ifdef PLATFORM_ESP8266
    wifi_promiscuous_enable(0);
#else
    esp_wifi_set_promiscuous(false);
#endif

    _running = false;
}

void WiFiSniffer::setChannel(uint8_t channel) {
    if (channel < 1 || channel > MAX_CHANNEL) return;

    _currentChannel = channel;
    _staticCurrentChannel = channel;

#ifdef PLATFORM_ESP8266
    wifi_set_channel(channel);
#else
    esp_wifi_set_channel(channel, WIFI_SECOND_CHAN_NONE);
#endif

    DEBUG2_PRINTF("[Sniffer] Channel set to %d\n", channel);
}

uint8_t WiFiSniffer::getChannel() const {
    return _currentChannel;
}

void WiFiSniffer::enableChannelHopping(bool enable) {
    _channelHopEnabled = enable;
    DEBUG_PRINTF("[Sniffer] Channel hopping %s\n", enable ? "enabled" : "disabled");
}

void WiFiSniffer::hopChannel() {
    uint8_t nextChannel = (_currentChannel % MAX_CHANNEL) + 1;
    setChannel(nextChannel);
}

void WiFiSniffer::onProbeRequest(ProbeRequestCallback callback) {
    _probeCallback = callback;
}

uint32_t WiFiSniffer::getPacketCount() const {
    return _packetCount;
}

uint32_t WiFiSniffer::getProbeCount() const {
    return _probeCount;
}

void WiFiSniffer::resetStats() {
    _packetCount = 0;
    _probeCount = 0;
}

bool WiFiSniffer::isRunning() const {
    return _running;
}

void WiFiSniffer::loop() {
    if (!_running) return;

    // Channel hopping
    if (_channelHopEnabled && (millis() - _lastHopTime >= CHANNEL_HOP_INTERVAL)) {
        hopChannel();
        _lastHopTime = millis();
    }
}

#ifdef PLATFORM_ESP32
void WiFiSniffer::promiscuousCallback(void* buf, wifi_promiscuous_pkt_type_t type) {
    if (type != WIFI_PKT_MGMT) return;

    wifi_promiscuous_pkt_t* pkt = (wifi_promiscuous_pkt_t*)buf;
    int8_t rssi = pkt->rx_ctrl.rssi;
    uint8_t channel = pkt->rx_ctrl.channel;

    parseProbeRequest(pkt->payload, pkt->rx_ctrl.sig_len, rssi, channel);
}
#endif

void WiFiSniffer::parseProbeRequest(const uint8_t* frame, int len, int8_t rssi, uint8_t channel) {
    if (len < sizeof(ieee80211_hdr)) return;

    // Increment packet counter
    Sniffer._packetCount++;

    // Parse frame control
    uint16_t frameControl = frame[0] | (frame[1] << 8);
    uint8_t frameType = (frameControl >> 2) & 0x03;
    uint8_t frameSubtype = (frameControl >> 4) & 0x0F;

    // Check if this is a probe request (type 0, subtype 4)
    if (frameType != FRAME_TYPE_MGMT || frameSubtype != FRAME_SUBTYPE_PROBE_REQ) {
        return;
    }

    // Skip if signal too weak
    if (rssi < RSSI_THRESHOLD) {
        return;
    }

    Sniffer._probeCount++;

    // Get source MAC (addr2 in management frame)
    const ieee80211_hdr* hdr = (const ieee80211_hdr*)frame;

    // Build probe info
    ProbeRequestInfo info;
    memcpy(info.srcMac, hdr->addr2, 6);
    info.rssi = rssi;
    info.channel = channel;
    info.timestamp = millis();
    info.isRandomMac = isRandomizedMac(info.srcMac);

    // Parse SSID from tagged parameters (offset 24 in frame)
    info.ssid[0] = '\0';
    info.ssidLen = 0;

    if (len > 24) {
        const uint8_t* tagged = frame + 24;
        int taggedLen = len - 24;
        int pos = 0;

        while (pos + 2 <= taggedLen) {
            uint8_t tagNum = tagged[pos];
            uint8_t tagLen = tagged[pos + 1];

            if (pos + 2 + tagLen > taggedLen) break;

            // SSID is tag 0
            if (tagNum == 0 && tagLen > 0 && tagLen <= 32) {
                memcpy(info.ssid, &tagged[pos + 2], tagLen);
                info.ssid[tagLen] = '\0';
                info.ssidLen = tagLen;
                break;
            }

            pos += 2 + tagLen;
        }
    }

    // Call callback if registered
    if (_probeCallback) {
        _probeCallback(&info);
    }
}

bool WiFiSniffer::isRandomizedMac(const uint8_t* mac) {
    // Randomized MACs have the locally administered bit set (bit 1 of first byte)
    // and are unicast (bit 0 is 0)
    return (mac[0] & 0x02) != 0;
}

// Helper function to format MAC address
String formatMac(const uint8_t* mac) {
    char buf[18];
    snprintf(buf, sizeof(buf), "%02X:%02X:%02X:%02X:%02X:%02X",
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    return String(buf);
}

// Helper function to parse MAC address from string
void parseMac(const String& macStr, uint8_t* mac) {
    int values[6];
    if (sscanf(macStr.c_str(), "%x:%x:%x:%x:%x:%x",
               &values[0], &values[1], &values[2],
               &values[3], &values[4], &values[5]) == 6) {
        for (int i = 0; i < 6; i++) {
            mac[i] = (uint8_t)values[i];
        }
    }
}
