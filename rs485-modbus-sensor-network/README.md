# RS485 Modbus sensor network with MQTT logging

Four sensor nodes measure temperature, humidity, pressure, soil moisture and rain. They report over a wired RS485 bus using Modbus RTU. An ESP32 master polls each node, keeps count of missed replies, and publishes everything to an MQTT broker over Wi-Fi. On a PC, a web dashboard shows the live readings and link health, and a Python script saves them to CSV files.

![Setup photo](docs/photos/setup.jpg)
> 📷 **Placeholder:** add a photo of the full setup as `docs/photos/setup.jpg`.

## The problem

I wanted to monitor temperature, humidity, pressure, soil moisture and rain at several points, and keep a record I could trust. Readings had to keep arriving for days without anyone resetting a board, so missed replies, reconnects and frozen nodes all had to be handled by the system itself.

This is the fifth version of the system. Earlier versions sent readings over ESP-NOW and then over Wi-Fi (see [How it evolved](#how-it-evolved)). This version moves the sensor data onto a wired RS485 bus and keeps Wi-Fi only for the link from the master to the PC.

With Wi-Fi, nodes dropped out and readings went missing, so I moved the sensor data to a wired RS485 bus, which keeps working over longer cables and in electrical noise enviroment.

## How it works

```
 Node 1 (SHT31) ─┐
 Node 2 (Rain/Soil)┤   RS485 bus          Wi-Fi / MQTT              CSV files
 Node 3 (BME280) ─┼── Modbus RTU ──► ESP32 master ──► MQTT broker ──► logger.py ──► sensors_data.csv
 Node 4 (SHT31) ─┘   9600 baud 8N1                  (on the PC)    │             system_health.csv
                                                                    └──► dashboard.html (live view in the browser)
```

- **Master:** every 2 seconds it reads the holding registers of one node, going round nodes 1 → 2 → 3 → 4, so each node is read about every 8 seconds. It also publishes a status message every 2 seconds.
- **Health tracking:** for each node the master keeps an online flag, a total count of missed replies and a count of misses in a row. A successful read resets the in-a-row count.
- **Reconnects:** the master retries Wi-Fi every 10 seconds and the MQTT broker every 5 seconds without blocking the Modbus polling.
- **Hardware watchdog:** each node sends a heartbeat every second on a GPIO pin to its own ATtiny85. If the ATtiny85 sees no heartbeat for 30 seconds, it waits a further 7 seconds and then pulses the node's reset line low for 100 ms (`firmware/watchdog_attiny85`).
- **Dashboard:** a single HTML page connects to the broker over MQTT WebSockets and shows a card per node plus a table of online status and missed replies, with rows that have recent misses highlighted.
- **Logger:** saves each node's reading at most once every 3 minutes, and logs every health message as it arrives.

## Hardware

| Part | Board | Sensor / role | Modbus link |
|---|---|---|---|
| Master | ESP32 | Modbus master + Wi-Fi/MQTT bridge | `Serial2`, RX 16 / TX 17 |
| Node 1 | ESP8266 (D1 mini pinout) | SHT31 temperature + humidity (I²C 0x44, SDA D1, SCL D2) | Hardware TX/RX |
| Node 2 | ESP32-S2 (S2 Mini) | Soil moisture (GPIO4) + rain sensor (GPIO5), analog | `Serial1`, RX 35 / TX 37 |
| Node 3 | ESP8266 (D1 mini pinout) | BME280 temperature, humidity, pressure (I²C 0x76 or 0x77, SDA D2, SCL D1) | SoftwareSerial, RX D6 / TX D7 |
| Node 4 | ESP8266 (D1 mini pinout) | SHT31 temperature + humidity (I²C 0x44, SDA D1, SCL D2) | Hardware TX/RX |
| Watchdog (one per node) | ATtiny85 at 1 MHz | Heartbeat in on PB0, reset out on PB1 | none |

Each node also needs an RS485 transceiver (the code comments name the MAX3485) and an ATtiny85 watchdog. The heartbeat pin is D5 on the ESP8266 nodes and GPIO6 on node 2. The ATtiny85 is programmed with a USBasp.

> ⚠️ Nodes 1 and 4 use the hardware serial port for Modbus, so disconnect the MAX3485 while uploading to them.

![Wiring diagram](docs/wiring.png)
> 🔌 **Placeholder:** add a wiring diagram as `docs/wiring.png` (RS485 bus, transceivers, sensors and the ATtiny85 watchdog).

## Modbus register map

All values are holding registers, stored ×100 as unsigned integers (25.50 °C → 2550), except pressure, which is whole hPa.

| Node ID | Register | Value |
|---|---|---|
| 1 | 100 | Temperature (°C ×100) |
| 1 | 101 | Humidity (% ×100) |
| 2 | 102 | Soil moisture (% ×100) |
| 2 | 103 | Rain sensor (% ×100) |
| 2 | 104 | Rain detected (1 if rain > 20 % or soil > 80 %) |
| 3 | 105 | Temperature (°C ×100) |
| 3 | 106 | Humidity (% ×100) |
| 3 | 107 | Pressure (hPa) |
| 4 | 108 | Temperature (°C ×100) |
| 4 | 109 | Humidity (% ×100) |

Node 2 converts its raw 12-bit ADC readings to percent with the calibration values at the top of its sketch (`SOIL_DRY_ADC`, `SOIL_WET_ADC`, `RAIN_DRY_ADC`, `RAIN_WET_ADC`).

## MQTT messages

| Topic | Sent by | Example payload |
|---|---|---|
| `esp/slave/data` | Master, after each successful read | `{"deviceID":1,"temp":25.5,"hum":50.12}` (node 3 adds `"press"`) |
| `esp/slave/data` | Master, node 2 | `{"deviceID":2,"soilMoisture":40.2,"rainMoisture":12.5,"rainDetected":0}` |
| `esp/master/status` | Master, every 2 s | `{"masterUptime":872,"nodes":[{"id":1,"online":true,"totalMiss":0,"rowMiss":0}, …]}` |

The values in the examples are illustrative.

## Logger output

`logger/logger.py` writes two files to `C:\SensorLogs` (change `LOG_DIR` to use another folder):

- **sensors_data.csv:** one row per node at most every 3 minutes (`SAVE_INTERVAL`), with the payload fields plus `log_time`.
- **system_health.csv:** one row per node for every status message: `log_time, master_uptime, node_id, online, total_miss, row_miss`.

## Repository layout

```
firmware/
  master_rtu/        ESP32 master (Modbus RTU → MQTT bridge)
    secrets.example.h  copy to secrets.h and fill in
  node1_sht31/       ESP8266 + SHT31, Modbus ID 1
  node2_rain_soil/   ESP32-S2 + soil and rain sensors, Modbus ID 2
  node3_bme280/      ESP8266 + BME280, Modbus ID 3
  node4_sht31/       ESP8266 + SHT31, Modbus ID 4
  watchdog_attiny85/ ATtiny85 hardware watchdog (PlatformIO project)
dashboard/
  dashboard.html     live view over MQTT WebSockets
logger/
  logger.py          MQTT → CSV logger
  requirements.txt
docs/                photos and wiring diagram (placeholders)
```

## Libraries

Install these with the Arduino Library Manager:

- [modbus-esp8266](https://github.com/emelianov/modbus-esp8266) by Alexander Emelianov (provides `ModbusRTU.h`): all boards
- [PubSubClient](https://github.com/knolleary/pubsubclient) by Nick O'Leary: master
- [ArduinoJson](https://arduinojson.org/) by Benoît Blanchon (the code uses the `StaticJsonDocument` API): master
- [Adafruit SHT31 Library](https://github.com/adafruit/Adafruit_SHT31): nodes 1 and 4
- [Adafruit BME280 Library](https://github.com/adafruit/Adafruit_BME280_Library) and Adafruit Unified Sensor: node 3
- Adafruit BusIO (installed with the Adafruit libraries)

Board packages: **esp32** by Espressif (master and node 2) and **esp8266** by ESP8266 Community (nodes 1, 3 and 4). The watchdog builds with [PlatformIO](https://platformio.org/) (`atmelavr` platform, Arduino framework).

Dashboard: loads [MQTT.js](https://github.com/mqttjs/MQTT.js) 4.3.7 from a CDN, so the browser needs internet access to load it.

Python: `paho-mqtt` 1.x (see `logger/requirements.txt`).

## How to run

1. Run an MQTT broker on the PC, for example [Mosquitto](https://mosquitto.org/), listening on port 1883, plus a WebSockets listener on port 9001 for the dashboard.
2. In `firmware/master_rtu/`, copy `secrets.example.h` to `secrets.h` and enter your Wi-Fi name, password and the broker's IP address.
3. Flash each ATtiny85 from `firmware/watchdog_attiny85` (`pio run -t upload` with a USBasp). Upload each node sketch to its board, then the master sketch.
4. Wire the RS485 bus and power everything up. The master prints each reading and any timeouts on the Serial Monitor at 115200 baud.
5. On the PC, set `MQTT_BROKER` in `logger/logger.py` to the broker's IP, then:
   ```
   pip install -r logger/requirements.txt
   python logger/logger.py
   ```
6. Set the broker's IP in the `mqtt.connect('ws://YOUR_BROKER_IP:9001')` line of `dashboard/dashboard.html` and open the file in a browser.

## Results

> ✏️ **Placeholder for Ruslan:** how long it ran, how many misses each node had, and a screenshot of the CSV or a chart.

## Notes

- **Watchdog wiring:** in the earlier Wi-Fi version, the code comments say the ATtiny85's reset output goes to the ESP's EN pin, which needs a 10 kΩ pull-up to 3.3 V.
- **Watchdog timeout:** a comment in the watchdog code says 5 seconds, but the value in the code is 30 seconds, plus the 7-second wait before the reset.
- **Node 3 heartbeat:** node 3 toggles its heartbeat pin once a second, while the other nodes send a short low pulse.
- **Below 0 °C:** temperatures are sent as unsigned 16-bit values, so readings below zero would not come through correctly.
- **CSV columns:** the logger takes the column names from the first row it writes. Node 2's fields differ from the others, so its rows don't line up with the header in `sensors_data.csv`.
- **Dashboard rain status:** the dashboard looks for an `isRaining` field, but the master sends `rainDetected`, so the rain card always shows DRY.

## How it evolved

| Version | Dates (2026) | How the nodes talked to the master |
|---|---|---|
| 1 | Jan 14–18 | ESP-NOW to an ESP32-S2 receiver with a web dashboard |
| 2 | Jan 18–20 | Wi-Fi: the master ran its own access point, nodes sent HTTP POST requests, web dashboard |
| 3 | Jan 20–23 | Same as version 2, plus the ATtiny85 hardware watchdog on every node |
| 4 | Jan 23–24 | Wi-Fi through a router instead of the master's access point; started moving nodes to MQTT |
| 5 | Jan 24–25 | **This version:** RS485 Modbus RTU, with the master bridging to MQTT and a CSV logger |
