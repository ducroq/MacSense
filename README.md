# MacSense

WiFi Probe Request Sniffer & Presence Detection System for ESP8266/ESP32

## Overview

MacSense monitors WiFi probe requests to detect device presence. When WiFi devices (phones, laptops, etc.) are not connected to a network, they periodically broadcast probe requests looking for known networks. MacSense captures these probes to determine which devices are nearby.

### Use Cases

- **Home Automation**: Turn on lights when you arrive home
- **Security Alerts**: Get notified when unknown devices appear
- **Occupancy Tracking**: Know who's home without cameras
- **Presence-based Actions**: Play a "dog bark" when strangers approach

## Features

- Captures WiFi probe requests in promiscuous mode
- Tracks known vs unknown devices
- **Learning Mode**: Press a button to automatically learn new devices (captures CLOSEST device only)
- Web dashboard for monitoring and configuration
- Configurable actions (GPIO, HTTP webhooks, MQTT, buzzer)
- Device arrival/departure events with cooldown periods
- MAC address vendor lookup
- MAC randomization detection
- Channel hopping for comprehensive coverage
- Persistent storage (survives reboots)
- Access Point fallback for initial setup

## Hardware Requirements

- **ESP8266**: NodeMCU, Wemos D1 Mini, or similar
- **ESP32**: Any ESP32 development board
- Optional: Relay module, buzzer/speaker, LED

### Wiring (Optional)

| Component | ESP8266 Pin | ESP32 Pin |
|-----------|-------------|-----------|
| Relay     | D1 (GPIO5)  | GPIO16    |
| Buzzer    | D2 (GPIO4)  | GPIO17    |
| Button    | Flash (GPIO0) | Boot (GPIO0) |
| LED       | Built-in (GPIO2) | GPIO2     |

## Installation

### Prerequisites

1. Install [VSCode](https://code.visualstudio.com/)
2. Install [PlatformIO extension](https://platformio.org/install/ide?install=vscode)

### Build & Upload

1. Clone or download this project
2. Open the folder in VSCode with PlatformIO
3. **Set up your credentials:**
   ```bash
   # Copy the secrets template
   cp src/secrets.h.example src/secrets.h
   ```
   Then edit `src/secrets.h` with your WiFi credentials:
   ```cpp
   #define WIFI_SSID     "YourNetworkName"
   #define WIFI_PASSWORD "YourPassword"
   ```
   > **Note:** `secrets.h` is gitignored and won't be committed to version control.

4. Build and upload:
   ```bash
   # For ESP8266
   pio run -e esp8266 -t upload

   # For ESP32
   pio run -e esp32 -t upload
   ```

5. Upload the web dashboard (optional but recommended):
   ```bash
   # For ESP8266
   pio run -e esp8266 -t uploadfs

   # For ESP32
   pio run -e esp32 -t uploadfs
   ```

6. Monitor serial output:
   ```bash
   pio device monitor
   ```

## Usage

### Learning Mode (Closest Device Capture)

The easiest way to register a specific device:

1. **Hold your device (phone/laptop) close to the sensor** (within 1-2 feet)
2. **Press and hold the FLASH button for 3+ seconds**
3. LED will blink rapidly indicating learning mode is active
4. The system continuously tracks the device with the **strongest signal (RSSI)**
5. Only the device physically nearest to the sensor will be captured
6. Press button again (or wait 60s) to save the device
7. Audio feedback confirms success (ascending tones) or failure (descending tone)

**Why closest device only?** This prevents accidentally registering neighbor's devices or distant signals. The learning mode uses `LEARNING_STRONGEST` mode by default, which only saves the device with the peak RSSI seen during the learning period.

**Tip**: During learning, press the button briefly (0.5-3 sec) to see the current strongest candidate in the serial console.

### Web Dashboard

1. Connect to the same WiFi network as MacSense
2. Check serial output for the IP address
3. Open `http://<device-ip>/` in your browser
4. The dashboard shows:
   - Real-time device presence and status
   - System statistics (heap, uptime, probe count)
   - Known device list with vendor info
   - Recent probe requests (up to 100 stored)
   - Learning mode controls and current candidate
   - Device and action management

### Access Point Mode

If MacSense cannot connect to WiFi (wrong credentials or timeout), it automatically starts in AP mode:

1. Connect to WiFi network: **MacSense-Setup**
2. Password: **macsense123**
3. Open browser to `http://192.168.4.1/`
4. Configure settings via web interface
5. Update WiFi credentials in `config.h` and re-upload

### Button Functions

| Press Duration | Action |
|----------------|--------|
| 0.5 - 3 sec    | Print status to Serial (shows current strongest candidate during learning) |
| 3+ seconds     | Start/stop learning mode (captures closest device only) |

### Serial Console

Connect at 115200 baud to see:
- Device arrivals and departures
- Unknown device alerts with vendor info
- Learning mode status and candidates
- System status (when button pressed briefly)
- Debug information (configurable level)

## Configuration

Configuration is split between two files:
- **`src/secrets.h`** - Credentials (WiFi, passwords) - **gitignored, never committed**
- **`src/config.h`** - All other settings

After editing, rebuild and upload.

### Credentials (secrets.h)

These are stored separately to avoid committing to git:

```cpp
// WiFi
#define WIFI_SSID           "YourSSID"
#define WIFI_PASSWORD       "YourPassword"

// AP mode password
#define AP_PASSWORD         "macsense123"

// Web auth (if enabled)
#define WEB_USERNAME        "admin"
#define WEB_PASSWORD        "admin"

// MQTT (if enabled)
#define MQTT_SERVER         "192.168.1.100"
#define MQTT_PORT           1883
#define MQTT_USER           ""
#define MQTT_PASSWORD       ""
```

### WiFi Settings (config.h)

```cpp
#define WIFI_CONNECT_TIMEOUT 20000  // ms - timeout before falling back to AP mode
```

### Access Point Settings (config.h)

```cpp
#define AP_SSID             "MacSense-Setup"  // AP name (password in secrets.h)
#define AP_CHANNEL          1
```

### Web Server Settings (config.h)

```cpp
#define WEB_SERVER_PORT     80
#define WEB_AUTH_ENABLED    false    // Enable HTTP basic auth (credentials in secrets.h)
```

### Sniffer Settings

```cpp
#define SNIFFER_CHANNEL     1       // WiFi channel to sniff (1-13)
#define CHANNEL_HOP_ENABLED true    // Hop through all channels
#define CHANNEL_HOP_INTERVAL 500    // ms between channel hops
#define MAX_CHANNEL         13      // Maximum channel number
#define RSSI_THRESHOLD      -80     // Ignore signals weaker than this (dBm)
```

### Tracker Settings

```cpp
#define MAX_KNOWN_DEVICES   50      // Max known devices to store
#define MAX_RECENT_DEVICES  100     // Max recent detections to keep
#define DEVICE_TIMEOUT      300000  // ms (5 min) - device considered "gone"
#define COOLDOWN_PERIOD     30000   // ms (30 sec) - min time between same device events
```

### Learning Mode Settings

```cpp
#define LEARNING_MODE_DURATION  60000   // ms (1 min) - default learning period
#define LEARNING_LED_BLINK_MS   200     // LED blink rate during learning
```

### Debug Settings

```cpp
#define DEBUG_LEVEL         1       // 0=off, 1=normal, 2=verbose
```

Debug levels:
- **0**: No debug output
- **1**: Normal output (device events, status)
- **2**: Verbose output (includes every probe request)

### Device Categories

Devices can be categorized for organization and filtering:

```cpp
enum DeviceCategory {
    CATEGORY_UNKNOWN = 0,   // Unclassified
    CATEGORY_FAMILY,        // Family members
    CATEGORY_FRIEND,        // Friends/guests
    CATEGORY_GUEST,         // Temporary guests
    CATEGORY_IGNORED,       // Devices to ignore
    CATEGORY_ALERT          // Devices that trigger alerts
};
```

### MQTT Integration

In `config.h`:
```cpp
#define MQTT_ENABLED        true      // Enable MQTT
#define MQTT_CLIENT_ID      "macsense"
#define MQTT_TOPIC_PREFIX   "macsense"
```

MQTT server/credentials are in `secrets.h` (see Credentials section above).

MQTT Topics (when enabled):
- `macsense/device/<mac>/arrived` - Device arrival (JSON payload with name, RSSI)
- `macsense/device/<mac>/left` - Device departure (name as payload)
- `macsense/unknown` - Unknown device detected (JSON with MAC, vendor, RSSI)
- `macsense/status` - Periodic status updates

## API Endpoints

The web server provides a RESTful API for integration with other systems.

### System Status

| Endpoint | Method | Description | Response |
|----------|--------|-------------|----------|
| `/api/status` | GET | System status and statistics | JSON with uptime, heap, device counts, learning status, candidate info |
| `/api/config` | GET | Get configuration values | JSON with timeout, cooldown, RSSI threshold, etc. |
| `/api/config` | POST | Update configuration | JSON body with settings |
| `/api/reboot` | POST | Reboot the device | Confirmation message |

Example `/api/status` response:
```json
{
  "uptime": 12345,
  "freeHeap": 23456,
  "known": 5,
  "present": 2,
  "probes": 5432,
  "packets": 10234,
  "channel": 6,
  "sniffing": true,
  "learning": true,
  "learningMode": 2,
  "learningTimeLeft": 45000,
  "candidate": {
    "mac": "AA:BB:CC:DD:EE:FF",
    "rssi": -45,
    "vendor": "Apple"
  },
  "ip": "192.168.1.100",
  "rssi": -50
}
```

### Device Management

| Endpoint | Method | Description | Request Body |
|----------|--------|-------------|--------------|
| `/api/devices` | GET | List all known devices | None |
| `/api/device` | GET | Get single device | Query param: `mac=XX:XX:XX:XX:XX:XX` |
| `/api/device` | POST | Add/update device | JSON: `{mac, name, category, actionArrive, actionLeave}` |
| `/api/device?mac=XX:XX:XX:XX:XX:XX` | DELETE | Remove device | None |

Example POST `/api/device`:
```json
{
  "mac": "AA:BB:CC:DD:EE:FF",
  "name": "John's iPhone",
  "category": 1,
  "actionArrive": 1,
  "actionLeave": 2
}
```

### Recent Detections

| Endpoint | Method | Description |
|----------|--------|-------------|
| `/api/recent` | GET | Get recent probe requests (ring buffer, newest first) |
| `/api/recent` | DELETE | Clear recent detections |

### Learning Mode

| Endpoint | Method | Description | Query Params |
|----------|--------|-------------|--------------|
| `/api/learning/start` | POST | Start learning mode | `duration` (seconds, optional) |
| `/api/learning/stop` | POST | Stop learning mode | None |

### Actions

| Endpoint | Method | Description | Request Body |
|----------|--------|-------------|--------------|
| `/api/actions` | GET | List all actions | None |
| `/api/action` | GET | Get single action | Query: `id=N` |
| `/api/action` | POST | Add/update action | JSON: `{id, type, name, param1, param2, param3, enabled}` |
| `/api/action?id=N` | DELETE | Remove action | None |
| `/api/action/execute?id=N` | POST | Execute action immediately | None |

Action types:
- `ACTION_GPIO_ON` (1): Turn GPIO on
- `ACTION_GPIO_OFF` (2): Turn GPIO off
- `ACTION_GPIO_PULSE` (3): Pulse GPIO
- `ACTION_HTTP_GET` (4): HTTP GET request
- `ACTION_HTTP_POST` (5): HTTP POST request
- `ACTION_MQTT_PUBLISH` (6): Publish MQTT message
- `ACTION_BUZZER` (7): Play buzzer tone
- `ACTION_PLAY_SOUND` (8): Play sound (ESP32 DAC)

## Home Assistant Integration

Example `configuration.yaml`:

```yaml
mqtt:
  sensor:
    - name: "MacSense Devices Present"
      state_topic: "macsense/status"
      value_template: "{{ value_json.present }}"
      icon: mdi:wifi

  binary_sensor:
    - name: "John's Phone"
      state_topic: "macsense/device/AA:BB:CC:DD:EE:FF/arrived"
      payload_on: "arrived"
      off_delay: 300  # 5 minutes
      device_class: presence

automation:
  - alias: "Welcome Home"
    trigger:
      - platform: mqtt
        topic: "macsense/device/+/arrived"
    action:
      - service: light.turn_on
        entity_id: light.living_room
      - service: notify.mobile_app
        data:
          message: "Someone arrived home"

  - alias: "Unknown Device Alert"
    trigger:
      - platform: mqtt
        topic: "macsense/unknown"
    action:
      - service: notify.mobile_app
        data:
          message: "Unknown device detected: {{ trigger.payload_json.mac }}"
          title: "Security Alert"
```

## Troubleshooting

### No devices detected

- **Check promiscuous mode**: Serial output should show "Sniffing active - monitoring probe requests"
- **MAC randomization**: Modern phones randomize MAC addresses when not connected. Solutions:
  - Use learning mode while device WiFi is ON (shows real MAC)
  - Check device WiFi settings and disable "Use random MAC" if available
  - Check device WiFi MAC in phone settings: Settings > WiFi > Advanced
- **RSSI threshold**: Increase `RSSI_THRESHOLD` in config.h (e.g., from -80 to -70) if signal is weak
- **Channel hopping**: Ensure `CHANNEL_HOP_ENABLED` is true to scan all channels
- **WiFi connection**: Cannot sniff while connected to WiFi - disconnect or use dedicated sniffer mode

### Web dashboard not loading

- **Check IP address**: Serial output shows IP address on startup
- **Network connection**: Ensure you're on the same WiFi network
- **AP mode**: If WiFi connection fails, device starts AP mode:
  - Connect to "MacSense-Setup" network (password: macsense123)
  - Open `http://192.168.4.1/`
- **Filesystem upload**: If dashboard shows basic interface, upload filesystem:
  ```bash
  pio run -e esp8266 -t uploadfs
  ```
- **Firewall**: Check if firewall is blocking port 80

### ESP8266 crashes or reboots

- **Memory**: Reduce `MAX_KNOWN_DEVICES` or `MAX_RECENT_DEVICES` in config.h
- **Power supply**: Ensure adequate 5V power (min 500mA recommended)
- **Heap memory**: Monitor free heap in dashboard or serial output
- **Watchdog timer**: Crashes show stack trace in serial - use exception decoder:
  ```bash
  pio device monitor -f esp8266_exception_decoder
  ```

### Learning mode captures wrong device

- **Distance**: Hold your device very close (1-2 feet) to the sensor during learning
- **Isolation**: Move away from other WiFi devices during learning
- **Check candidate**: Press button briefly during learning to see strongest candidate RSSI
- **Manual verification**: After learning, check the captured MAC matches your device

### Device shows as "Away" when present

- **Timeout too short**: Increase `DEVICE_TIMEOUT` in config.h (default 5 min)
- **Screen off**: Some devices probe less frequently when screen is off
- **Power saving**: Some phones reduce WiFi activity in power saving mode
- **Signal strength**: Device might be too far - check RSSI values in dashboard

### Actions not triggering

- **Cooldown period**: `COOLDOWN_PERIOD` prevents rapid re-triggering (default 30 sec)
- **Action configuration**: Verify action is assigned to device (actionOnArrive/actionOnLeave)
- **MQTT connection**: Check MQTT broker connectivity in serial output
- **HTTP endpoints**: Verify URLs are reachable from ESP device

### High memory usage

- **Reduce buffers**: Lower `MAX_RECENT_DEVICES` to reduce ring buffer size
- **Disable verbose logging**: Set `DEBUG_LEVEL` to 1 or 0
- **Use 4MB boards**: For ESP8266, use `esp8266_4mb` environment in platformio.ini
- **Monitor heap**: Use `/api/status` to check free heap (should be >10KB)

### Serial output shows "Sniffer init failed"

- **Platform mismatch**: Verify you're using correct environment (esp8266 vs esp32)
- **WiFi connected**: Cannot start sniffer while connected to WiFi
- **Previous state**: Try rebooting the device (power cycle or `/api/reboot`)

## Technical Notes

### MAC Randomization

Modern iOS and Android devices randomize their MAC addresses when not connected to WiFi (locally administered bit set). MacSense detects these but they're not useful for persistent tracking. Best approaches:

1. **Use learning mode**: Enter learning while device WiFi is ON and connected (uses real MAC)
2. **Check device settings**: Find real MAC in device WiFi settings
3. **Disable randomization**: Some devices allow disabling "Private WiFi Address" or "Use random MAC"

### ESP Platform Limitations

- **Cannot sniff while connected to WiFi**: Hardware limitation - must choose between web UI (WiFi connected) or sniffing (WiFi disconnected)
- **Web UI requires WiFi**: To use web interface, device must be connected to WiFi (sniffing paused)
- **Solution**: Use MQTT/HTTP actions for automation while sniffing, or toggle modes as needed

### Channel Hopping

With `CHANNEL_HOP_ENABLED`, MacSense cycles through WiFi channels 1-13 every 500ms. This ensures devices on any channel are detected, but means:
- Each channel is only monitored ~8% of the time
- Devices may not be seen on every probe if they probe while on different channel
- Increase `CHANNEL_HOP_INTERVAL` for longer dwell time per channel

### Probe Request Frequency

Device probe frequency varies:
- **Screen on**: Every 5-60 seconds
- **Screen off**: Every 60-300 seconds (or disabled)
- **Connected to WiFi**: No probe requests (uses real connection)

Adjust `DEVICE_TIMEOUT` based on expected probe frequency.

### RSSI and Distance

RSSI (Received Signal Strength Indicator) is measured in dBm:
- **-30 to -50**: Excellent (very close, <5 feet)
- **-50 to -60**: Good (close, 5-15 feet)
- **-60 to -70**: Fair (medium range, 15-30 feet)
- **-70 to -80**: Weak (far, 30-50 feet)
- **Below -80**: Very weak (may not be reliable)

Learning mode captures the device with the **strongest** (highest) RSSI value, ensuring it's the closest device.

## Performance

Typical specifications:
- **ESP8266 (NodeMCU)**: ~2000 probes/min, ~25KB free heap
- **ESP32**: ~3000 probes/min, ~200KB free heap
- **Channel hop**: 13 channels @ 500ms = full scan every 6.5 seconds
- **Storage**: ~50 known devices, 100 recent detections in ring buffer

## Legal Notice

This tool is intended for personal use on your own property and network. Respect privacy laws in your jurisdiction. Do not use this to track people without their knowledge and consent. WiFi probe request monitoring may be subject to legal restrictions in some areas.

## License

MIT License - Use at your own risk. See LICENSE file for details.

## Credits

Built with:
- PlatformIO
- Arduino framework for ESP8266/ESP32
- ArduinoJson library
- PubSubClient (MQTT)

## Support

For issues, questions, or contributions:
1. Check serial output at 115200 baud for error messages
2. Review this README and troubleshooting section
3. Check device status via web dashboard `/api/status`
4. Enable verbose logging (`DEBUG_LEVEL=2`) for detailed diagnostics
