# Sleep Optimizer

```mermaid
flowchart LR
  CAM["Camera node<br/>XIAO ESP32S3 + Grove Vision AI V2"] -->|MQTT| BRK["Mosquitto + Home Assistant"]
  BRK <-->|MQTT| RACK["Rack node<br/>ESP32-S3"]
  BMKG["BMKG API"] -->|HTTPS| RACK
  RACK -->|IR| AC["Panasonic AC"]
  RACK <-->|BLE| WIN["Window node<br/>ESP32-WROOM"]
  APP["Nyenyak web app"] -->|HTTP| RACK
```

## Nodes

| Node | Board | Job |
|---|---|---|
| Camera | XIAO ESP32S3 + Grove Vision AI V2 + OV5647 | Runs a pose model on the Grove, turns body movement into a still / light / restless reading every 30 s, deep-sleeps 09:00–20:00 |
| Rack | ESP32-S3-DevKitC-1 N16R8 | SHT31 room sensor, PID cooling with BMKG weather feed-forward, restlessness-based setpoint tuner, smart wake, IR control of the AC, demo blower (PWM), Home Assistant discovery, serves the Nyenyak app |
| Window | ESP32-WROOM | Curtain motor through a relay H-bridge and IRLZ44N PWM, current and voltage sensing for stall detection, taught open/closed positions |

## Course criteria

| # | Criterion | Where |
|---|---|---|
| 1 | External I/O | SHT31 (I²C), IR LED and receiver, motor current/voltage (ADC), relays |
| 2 | Deep sleep / watchdog | Camera deep sleep outside 20:00–09:00; task watchdog on the rack's climate task and the window's motor task |
| 3 | Multitasking | FreeRTOS tasks: net, ble, weather, climate (rack); motor (window); MQTT (camera) |
| 4 | Web server / external API | BMKG forecast over HTTPS (TLS 1.3); the rack serves the Nyenyak app and a JSON API |
| 5 | Nonvolatile storage | NVS: setpoint, alarm, learned AC remote frame, curtain calibration; FFat: the web app |
| 6 | PWM | Curtain motor (20 kHz) and demo blower (manual duty and frequency from Home Assistant) |
| 7 | Bluetooth / Wi-Fi | BLE rack ↔ window, Wi-Fi + MQTT to Home Assistant |
| 8 | OTA | All three nodes update from a firmware URL sent over MQTT |
| 9 | Smartphone app | Nyenyak, a Dioxus (Rust → WebAssembly) web app added to the iPhone home screen |

## Repository

| Path | Contents |
|---|---|
| `rack_node/` | PlatformIO firmware for the rack node, including the partition table `app3M_fat9M_16MB.csv` |
| `window_node/` | PlatformIO firmware for the window node |
| `camera_node/` | PlatformIO firmware for the camera node |
| `nyenyak/` | Dioxus web app (Rust), built into `rack_node/data/` |
| `dashboard/` | Home Assistant dashboard YAML |
| `kicad/` | Window node schematic (`.kicad_sch`) and PCB (`.kicad_pcb`), custom footprints in `External Modules.pretty/`, custom symbols in `External Boards.kicad_sym` |

## Tech stack

| Area | Used |
|---|---|
| Firmware | PlatformIO, Arduino-ESP32 3.3 (pioarduino), FreeRTOS |
| Libraries | NimBLE-Arduino, PubSubClient, ArduinoJson 7, Adafruit SHT31, IRremoteESP8266, Seeed_Arduino_SSCMA |
| Edge AI | Grove Vision AI V2 (Himax WiseEye2), Human Pose Detection model via SenseCraft AI |
| Home side | Home Assistant OS and Mosquitto on Proxmox, MQTT discovery |
| App | Dioxus 0.7 (Rust → WebAssembly), served from the rack's FFat partition |

## Getting started

1. Copy `include/secrets.example.h` to `include/secrets.h` in each node folder and fill in your Wi-Fi and MQTT details. `secrets.h` is gitignored.
2. Open a node folder in PlatformIO and upload. The rack node rebuilds the ESP-IDF libraries once to enable TLS 1.3 (needed for BMKG), so its path must not contain spaces and the first build needs internet.
3. Load the Human Pose Detection model onto the Grove Vision AI V2 with SenseCraft AI.
4. Build the app and upload it to the rack: `cd nyenyak && ./deploy.sh`, then `cd ../rack_node && pio run -t uploadfs`.
5. The rack's entities appear in Home Assistant automatically under **Sleep Optimizer**.

## MQTT topics

| Topic | Direction | Content |
|---|---|---|
| `sleep/camera/epoch`, `sleep/camera/state` | camera → rack, HA | 30 s movement reading and sleep state |
| `rack/state` | rack → HA | Room, setpoint, AC, sleep, wake and blower state (JSON, every 2 s) |
| `rack/set/<key>` | HA → rack | Setpoint, mode, swing, alarm, smart wake, blower demo settings |
| `window/cmd`, `window/state` | HA ↔ rack ↔ window | Curtain commands and status (relayed over BLE) |
| `rack/ota`, `window/ota`, `camera/ota` | HA → nodes | Firmware URL for an OTA update (send without retain) |