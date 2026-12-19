# IoT-Based Air Quality & Pollution Monitoring Dashboard

![Project overview](docs/project-overview.png)

An IoT system that measures air-quality parameters (PM2.5, PM10, gas index, temperature, humidity) with an **ESP32**, sends them over **Wi-Fi using MQTT**, shows them on a **live Node-RED dashboard**, logs them to **ThingSpeak**, and sends a **push alert to a phone** when pollution crosses a safe limit.

The project is fully **simulated in Wokwi** (VS Code + PlatformIO), so no physical hardware is required to run it.

## Table of contents

- [Features](#features)
- [Architecture](#architecture)
- [Hardware and simulation mapping](#hardware-and-simulation-mapping)
- [Alert and AQI logic](#alert-and-aqi-logic)
- [MQTT topics and payload](#mqtt-topics-and-payload)
- [Repository structure](#repository-structure)
- [How to run](#how-to-run)
- [Screenshots](#screenshots)
- [Results](#results)
- [Limitations and future work](#limitations-and-future-work)
- [Tech stack](#tech-stack)
- [Author](#author)

## Features

- Real-time sensing: PM2.5, PM10, gas index (MQ-135), temperature, humidity
- AQI calculation from PM2.5 using the Indian **CPCB** breakpoints, with a category (Good to Severe)
- MQTT publishing of JSON data every 5 seconds
- Two live dashboards: a **Node-RED** dashboard (gauges, AQI, trend chart) and a **standalone HTML** dashboard that needs no installation
- Alert layer: on-device LED and buzzer, plus a phone push notification (ntfy.sh) with a 5-minute cooldown
- Long-term cloud logging and charts on ThingSpeak

## Architecture

```mermaid
flowchart LR
    S[Sensors<br/>DHT22 / Gas / PM] --> E[ESP32]
    E -- Wi-Fi + MQTT JSON --> B[(HiveMQ Broker)]
    B --> N[Node-RED]
    B --> H[HTML Dashboard]
    N --> D[Live Dashboard]
    N --> A[ntfy Push Alert]
    N --> T[ThingSpeak]
    E --> L[LED + Buzzer]
```

## Hardware and simulation mapping

Wokwi has no MQ-135 or PM sensor, so potentiometers stand in for them in the simulation. On real hardware you would use the sensors in the last column.

| Signal | Simulated with | ESP32 pin | Real sensor |
|---|---|---|---|
| Temperature / Humidity | DHT22 | GPIO 4 | DHT22 |
| Gas index | Potentiometer | GPIO 34 (ADC) | MQ-135 |
| PM2.5 | Potentiometer | GPIO 35 (ADC) | SDS011 / PMS5003 |
| PM10 | Potentiometer | GPIO 32 (ADC) | SDS011 / PMS5003 |
| Alert LED (via 220 ohm) | LED | GPIO 26 | LED |
| Alert buzzer | Buzzer | GPIO 27 | Buzzer |

## Alert and AQI logic

An alert is raised when **PM2.5 > 100 ug/m3** or **gas index > 2500**. The alert switches on the LED and buzzer, shows a red banner or status on the dashboards, and sends a phone notification.

AQI is computed from PM2.5 with CPCB breakpoints (instantaneous reading, for demonstration):

| PM2.5 (ug/m3) | AQI | Category |
|---|---|---|
| 0 - 30 | 0 - 50 | Good |
| 31 - 60 | 51 - 100 | Satisfactory |
| 61 - 90 | 101 - 200 | Moderate |
| 91 - 120 | 201 - 300 | Poor |
| 121 - 250 | 301 - 400 | Very Poor |
| 250+ | 401 - 500 | Severe |

## MQTT topics and payload

- Broker: `broker.hivemq.com:1883` (public broker, so use a unique topic prefix)
- Data topic: `airquality/shrishti/node1/data`
- Alert topic: `airquality/shrishti/node1/alert`

Sample payload:

```json
{"temp":24,"hum":40,"gas":2110,"pm25":101,"pm10":68,"aqi":239,"category":"Poor","alert":true}
```

## Repository structure

```
.
├── firmware/                 PlatformIO + Wokwi project (ESP32, Arduino framework)
│   ├── src/main.cpp
│   ├── platformio.ini
│   ├── wokwi.toml
│   └── diagram.json
├── node-red/                 Importable Node-RED flows
│   ├── node-red-flow.json        Live dashboard
│   ├── ntfy-alert-flow.json      Phone push alert
│   └── thingspeak-flow.json      Cloud logging
├── dashboard/
│   └── dashboard.html        Standalone browser dashboard (MQTT over WebSockets)
└── docs/
    ├── project-overview.png  One-image project summary
    └── screenshots/          Project screenshots
```

## How to run

> **Tip:** keep the project in a short path without spaces or special characters (for example `C:\pio-projects\iot-air-quality-monitor`). Spaces and `&` in folder names can break PlatformIO builds.

### 1. Firmware (Wokwi simulation)

1. Install **VS Code**, the **PlatformIO IDE** extension and the **Wokwi Simulator** extension. Get a free Wokwi license with `F1` -> *Wokwi: Request a Free License*.
2. Open the **`firmware/`** folder in VS Code (not the repo root, because `wokwi.toml` lives inside `firmware/`).
3. Build in the terminal: `python -m platformio run`. The first build takes several minutes; later builds take 1-2 minutes. From the repo root you can also run `python -m platformio run -d firmware`.
4. Start the simulation: `F1` -> *Wokwi: Start Simulator*.
5. In the serial monitor you should see `WiFi connected`, `MQTT connected`, then a `[PUBLISHED] {...}` line every 5 seconds. Turn the potentiometers to change the readings.

Keep the simulator running; all dashboards below get their data from it.

### 2. Node-RED dashboard

1. Install Node.js, then run `npm install -g --unsafe-perm node-red`, then start it with `node-red`.
2. Open `http://localhost:1880`. Go to Menu -> Manage palette -> Install and add `node-red-dashboard`.
3. Menu -> Import -> `node-red/node-red-flow.json` -> **Deploy**.
4. Open `http://localhost:1880/ui` and choose the **Air Quality** tab from the side menu.

### 3. Phone alerts (ntfy)

1. Install the **ntfy** app on your phone and subscribe to your own unique topic.
2. Import `node-red/ntfy-alert-flow.json`, set the same topic in the function node (`TOPIC`), and **Deploy**.

### 4. ThingSpeak logging

1. Create a ThingSpeak channel with 7 fields: PM2.5, PM10, Gas, Temperature, Humidity, AQI, Alert.
2. Import `node-red/thingspeak-flow.json`, paste your **Write API Key** in the function node (`API_KEY`), and **Deploy**. The free plan allows one update every 15 seconds; the flow limits itself to one per 20 seconds.

### 5. Standalone HTML dashboard (no installation)

Double-click `dashboard/dashboard.html` to open it in a browser. It connects straight to HiveMQ over WebSockets and subscribes to `airquality/shrishti/node1/#`, so it works without Node-RED. It needs an internet connection. To use your own topic, change the `TOPIC` line inside the file.

### 6. Check the raw MQTT messages (optional)

Open `hivemq.com/demos/websocket-client`, click **Connect**, and subscribe to `airquality/shrishti/#`.

> **Security note:** never commit your ThingSpeak API key or any bot token. The flows in this repo contain placeholders only.

## Screenshots

| | |
|---|---|
| **Wokwi circuit** | **Serial monitor: MQTT publish** |
| ![Wokwi circuit](docs/screenshots/01-wokwi-circuit.png) | ![Serial monitor](docs/screenshots/02-serial-monitor-mqtt-publish.png) |
| **HiveMQ MQTT messages** | **Node-RED flow** |
| ![HiveMQ](docs/screenshots/03-hivemq-mqtt-messages.png) | ![Node-RED flow](docs/screenshots/04-node-red-flow.png) |

### Node-RED live dashboard
![Node-RED dashboard](docs/screenshots/05-node-red-dashboard.png)

### Standalone HTML dashboard
![HTML dashboard](docs/screenshots/09-html-dashboard.png)

### Phone push alerts
<img src="docs/screenshots/06-ntfy-phone-alerts.jpg" width="320" alt="ntfy phone alerts">

### ThingSpeak charts
![ThingSpeak charts 1](docs/screenshots/07-thingspeak-charts-1.png)
![ThingSpeak charts 2](docs/screenshots/08-thingspeak-charts-2.png)

## Results

- Sensor data reaches the dashboards within about 5 seconds of a change.
- With PM2.5 = 101 ug/m3 the system reports AQI 239 (Poor), lights the LED, sounds the buzzer, shows the alert on the dashboard and sends a phone notification.
- Readings are logged on ThingSpeak and plotted as live charts.

## Limitations and future work

- Simulation only: potentiometers replace the real MQ-135 and PM sensor. Real sensors need warm-up time and calibration against a reference monitor.
- MQ-135 gives a relative gas index, not exact CO2 in ppm.
- AQI is calculated from the instantaneous PM2.5 value, while official AQI uses 24-hour averages.
- A public MQTT broker is used for the demo. A production system should use TLS and authentication.
- Planned: multiple nodes on a city map (Grafana or Node-RED map), solar power, an IP65 enclosure, TinyML pollution forecasting.

## Tech stack

ESP32 (Arduino framework) · PlatformIO · Wokwi · MQTT (HiveMQ) · Node-RED · ThingSpeak · ntfy.sh · ArduinoJson · PubSubClient

## Author

Shrishti Gupta
