# Embedded and IoT projects

Hardware and firmware projects by Ruslan Khabsa: sensor nodes, industrial protocols and the scripts that collect their data.

I'm an electronics and telecommunications engineer. By day I find and fix faults on live electrical, HVAC and water-feature systems; in my own time I build sensor networks, firmware and Python tools, and test them until they run reliably. 

## Projects

| Project | What it is | Built with |
|---|---|---|
| [RS485 Modbus sensor network](rs485-modbus-sensor-network/) | Four sensor nodes on an RS485 bus, polled by an ESP32 master that publishes to MQTT, with ATtiny85 hardware watchdogs, a live web dashboard and a Python logger that saves readings and link health to CSV | ESP32, ESP8266, ESP32-S2, ATtiny85, Modbus RTU, RS485, MQTT, JavaScript, Python |

Each project folder has its own README with the hardware, wiring, libraries and how to run it.

## Before you upload anything

Wi-Fi names, passwords and broker addresses are kept out of the code. Copy each `secrets.example.h` to `secrets.h` and fill in your own values; `secrets.h` is ignored by Git.
