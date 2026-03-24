# Charge Point Status Reporter  
**Task 01 — ESP32 / ESP-IDF / Wokwi Simulation**

## Repository
- https://github.com/Atakos254/ESP32_ChargePoint

## Quick setup
1. Clone:
```bash
git clone https://github.com/Atakos254/ESP32_ChargePoint.git
cd ESP32_ChargePoint
```
2. Build (ESP-IDF):
```bash
idf.py set-target esp32
idf.py build
```
3. Flash:
```bash
idf.py -p COMx flash monitor
```

## Overview
This project implements a minimal ESP32-based charge-point status node using **ESP-IDF v5.x** in **C**. The node connects to Wi-Fi in station mode, publishes charger telemetry to an MQTT broker every 5 seconds, subscribes to remote command messages, updates charger state accordingly, and reflects state changes on an RGB LED.

The solution was developed without physical hardware and validated using **Wokwi** simulation. The firmware is structured as a standard ESP-IDF project with reusable logic placed in `components/`, and configuration values exposed through **Kconfig** and persisted in **NVS** where applicable.

## Simulation Method
This project was simulated in **Wokwi** using an ESP32 board and an external RGB LED connected through current-limiting resistors. Wokwi was selected because it allowed visual validation of the charger state machine, serial debug logging, Wi-Fi connectivity to `Wokwi-GUEST`, and MQTT publish/subscribe behavior without requiring physical hardware.

The firmware source itself is provided as a standard **ESP-IDF project folder** in this submission. For simulation, the firmware was built locally with ESP-IDF and the generated firmware image was uploaded to Wokwi to verify runtime behavior.

This approach was chosen because it allowed:
- visual verification of LED state changes
- serial log inspection
- Wi-Fi connection testing
- MQTT publish/subscribe validation
- live remote command testing without physical hardware

A browser MQTT client was used alongside Wokwi to publish commands and confirm state transitions.

**Wokwi project:**  
`https://wokwi.com/projects/458684802346025985`

## Features
- ESP32 firmware using **ESP-IDF** only, no Arduino framework
- Wi-Fi in **Station mode**
- Wi-Fi credentials loaded from **NVS**, with fallback to **Kconfig defaults**
- MQTT publish to a public broker every 5 seconds
- MQTT subscribe for remote command handling
- Minimum two-task **FreeRTOS** architecture
- Inter-task command delivery using a **FreeRTOS queue**
- RGB LED charger-state indication
- Runtime support for Wi-Fi credential update through MQTT command
- Reusable project modules under `components/`

## Functional Summary
The simulated charge point behaves as follows:

- On boot, charger state starts in `IDLE`
- LED is **Blue** in `IDLE`
- Charger telemetry is simulated and updated every second
- Telemetry is published to MQTT every 5 seconds
- Incoming MQTT commands can transition the charger between `IDLE`, `CHARGING`, and `FAULT`
- LED color reflects charger state:
  - **Blue** = `IDLE`
  - **Green** = `CHARGING`
  - **Red blinking at 2 Hz** = `FAULT`

## Project Structure
```text
Task01_ESP32_ChargePoint/
├── CMakeLists.txt
├── sdkconfig
├── README.md
├── main/
│   ├── CMakeLists.txt
│   ├── Kconfig.projbuild
│   └── main.c
├── components/
│   ├── charger_core/
│   │   ├── CMakeLists.txt
│   │   ├── include/
│   │   │   └── charger_core.h
│   │   └── charger_core.c
│   ├── led_ctrl/
│   │   ├── CMakeLists.txt
│   │   ├── include/
│   │   │   └── led_ctrl.h
│   │   └── led_ctrl.c
│   ├── wifi_mgr/
│   │   ├── CMakeLists.txt
│   │   ├── include/
│   │   │   └── wifi_mgr.h
│   │   └── wifi_mgr.c
│   ├── mqtt_mgr/
│   │   ├── CMakeLists.txt
│   │   ├── include/
│   │   │   └── mqtt_mgr.h
│   │   └── mqtt_mgr.c
│   └── config_store/
│       ├── CMakeLists.txt
│       ├── include/
│       │   └── config_store.h
│       └── config_store.c
├── docs/
│   ├── schematic.pdf
│   └── pcb_layout.png
└── media/
    ├── wokwi_idle.png
    ├── wokwi_charging.png
    ├── wokwi_stop_charge.png
    ├── wokwi_fault.png
    └── wokwi_reset_fault.png
Software Architecture
FreeRTOS Tasks

This implementation uses two primary FreeRTOS tasks:

1. charger_task

Responsible for:

charger state ownership

queue command processing

simulated voltage/current updates

uptime tracking

state transition logging

LED state updates

2. network_task

Responsible for:

checking connectivity state

retrieving telemetry snapshot

publishing telemetry to MQTT every configured interval

Inter-Task Communication

A FreeRTOS queue is used to pass typed command messages from the MQTT layer into the charger core. This avoids direct global-variable based inter-task control and keeps application state transitions centralized.

Components
charger_core

Owns the charger state machine and telemetry simulation.

led_ctrl

Controls the RGB LED and fault blinking timer.

wifi_mgr

Initializes Wi-Fi in station mode and manages reconnect behavior.

mqtt_mgr

Connects to the MQTT broker, subscribes to the command topic, parses commands, and publishes telemetry.

config_store

Initializes NVS, loads saved runtime config, and stores updated Wi-Fi credentials.

Configuration

Project-specific configuration options are defined in:

main/Kconfig.projbuild

These options are loaded through idf.py menuconfig.

Kconfig Options
Option	Description	Default
CONFIG_WIFI_SSID	Default Wi-Fi SSID	Wokwi-GUEST
CONFIG_WIFI_PASSWORD	Default Wi-Fi password	empty
CONFIG_MQTT_BROKER_URI	MQTT broker URI	mqtt://broker.hivemq.com
CONFIG_DEVICE_ID	Device ID used in topics and payloads	CHJ-ESP32-001
CONFIG_PUBLISH_PERIOD_S	Telemetry publish interval in seconds	5
NVS Configuration Behavior

Wi-Fi credentials are not hard-coded in the firmware logic. On boot, the firmware:

initializes NVS

attempts to load saved Wi-Fi credentials from NVS

falls back to Kconfig defaults if no saved values exist

This allows the project to support persistent runtime Wi-Fi configuration updates.

MQTT Topic Map
Direction	Topic
Publish	charger/CHJ-ESP32-001/status
Subscribe	charger/CHJ-ESP32-001/cmd

If the device ID is changed in Kconfig, the topic strings update accordingly.

JSON Telemetry Payload

The node publishes a JSON status payload every 5 seconds. Example:

{
  "device_id": "CHJ-ESP32-001",
  "uptime_s": 21,
  "voltage_V": 232.73,
  "current_A": 0.00,
  "charge_state": "IDLE",
  "wifi_connected": true,
  "mqtt_connected": true
}
Included fields

device_id

uptime_s

voltage_V

current_A

charge_state

wifi_connected

mqtt_connected

Command Reference

Commands are published to the command topic:

charger/CHJ-ESP32-001/cmd

Supported commands:

Command	Action
START_CHARGE	Switch charger state to CHARGING
STOP_CHARGE	Switch charger state to IDLE
INJECT_FAULT	Force charger state to FAULT
RESET_FAULT	Clear fault and return to IDLE
SET_WIFI:ssid,password	Save new credentials to NVS and reconnect Wi-Fi
Charger State Logic
IDLE

current = 0.0 A

LED = blue

CHARGING

current follows random walk between 4.0 A and 16.0 A

LED = green

FAULT

current = 0.0 A

LED = blinking red at 2 Hz

Telemetry Simulation

No physical sensors were used. Electrical values are simulated as follows:

Voltage begins near 230.0 V

Voltage follows a bounded random walk in the range 220.0 V to 240.0 V

Current is state-dependent:

IDLE → 0.0 A

CHARGING → bounded random walk between 4.0 A and 16.0 A

FAULT → 0.0 A

This approach provides realistic changing telemetry while remaining hardware-independent.

RGB LED Wiring in Wokwi

The Wokwi simulation uses one external common-cathode RGB LED with 220Ω resistors.

GPIO mapping

Red = GPIO21

Green = GPIO19

Blue = GPIO18

LED behavior

IDLE → Blue ON

CHARGING → Green ON

FAULT → Red blinking at 2 Hz

Build Instructions
Prerequisites

ESP-IDF v5.x

Python environment configured for ESP-IDF

Wokwi account for simulation

Build
idf.py set-target esp32
idf.py menuconfig
idf.py build
idf.py uf2
Running in Wokwi

Open the Wokwi ESP32 project

Ensure the RGB LED wiring in diagram.json matches the firmware GPIO assignments

Upload the built firmware image

Start simulation

Open the serial monitor

Observe:

startup logs

Wi-Fi connection

MQTT connection

telemetry publish logs

LED state behavior

Browser MQTT Test Procedure

A browser MQTT client can be used to validate command handling.

Subscribe to telemetry:
charger/CHJ-ESP32-001/status
Publish commands to:
charger/CHJ-ESP32-001/cmd
Example test sequence

START_CHARGE

STOP_CHARGE

INJECT_FAULT

RESET_FAULT

Expected results

START_CHARGE → LED turns green, telemetry state becomes CHARGING

STOP_CHARGE → LED turns blue, telemetry state becomes IDLE

INJECT_FAULT → LED blinks red, telemetry state becomes FAULT

RESET_FAULT → LED returns blue, telemetry state becomes IDLE

Hardware Design Notes

In addition to the Wokwi simulation, the deliverables include a separate custom hardware design showing the board this firmware would run on.

The schematic includes:

ESP32-WROOM-32

5V power input

3.3V LDO regulator

USB-UART bridge for flashing and logging

RGB LED transistor/MOSFET driver stage

decoupling capacitors

antenna keep-out note

A basic two-layer PCB layout screenshot is also included for the hardware portion of the task.

Design Decisions

ESP-IDF only: selected to align strictly with the assessment requirement

Queue-based command flow: chosen to avoid direct inter-task global control

Kconfig + NVS split: Kconfig provides deployment defaults, while NVS provides runtime persistence

Separate modules in components/: improves maintainability and readability

Wokwi simulation: chosen to validate firmware behavior without hardware while still demonstrating live IoT interaction

Manual JSON formatting: used to keep dependencies low and the implementation straightforward

Assumptions

Public broker availability may vary briefly at startup, so MQTT connection may succeed after Wi-Fi is already up

Wokwi is used for behavioral verification, not RF or power validation

The custom schematic and PCB layout are intended for design review only and were not fabricated

The runtime Wi-Fi update command is implemented as a basic configuration path, not a full provisioning UX

Deliverables Included

ESP-IDF project folder

firmware source in C

Wokwi simulation link

schematic PDF

PCB layout screenshot

README with configuration, MQTT topic map, simulation instructions, and design notes

LLM Disclosure

An LLM (GPT) was used as a development support tool for:

solution planning

architecture review

code scaffolding assistance

documentation drafting

All implementation decisions, integration steps, simulation setup, and validation were reviewed and executed by the author.