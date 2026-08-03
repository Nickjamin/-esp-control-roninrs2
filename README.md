# DJI Ronin RS 2 Tracking Controller

## Overview

This repository contains the ESP32-S3 firmware serving as the hardware bridge for a computer vision tracking proof-of-concept. The system is designed to translate high-level targeting data—specifically from a headless Raspberry Pi 5 running ArUco marker tracking scripts—into proprietary CAN bus commands to drive a DJI Ronin RS 2 gimbal. Included is also a simple python program to test the tracking ability.

## System Architecture

* **MCU:** ESP32-S3 operating a FreeRTOS environment for deterministic task scheduling (CAN RX, Control Loop, Feedback).
* **Vision Processing (External):** Headless Raspberry Pi 5.
* **Gimbal Interface:** DJI CAN protocol implementation (`gimbal.cpp`, `crc.cpp`) handling frame construction, hardware calibration, and proprietary motion commands.
* **IMU Feedback:** Local MPU6050 (via I2C) for secondary attitude feedback.
* **Build System:** PlatformIO.
```mermaid
graph TD  
    Pi[Pi 5] -->|10 Byte Package\nUSB Serial| ESP[ESP32-S3]
    ESP -->|DJI SDK Protocol\nCAN Board| Ronin[Ronin RS 2]
```

---

## Hardware Setup

* **ESP32-S3 CAN Transceiver:** `TX: GPIO 5` | `RX: GPIO 4` (1Mbps baud rate)
* **Waveshare SN65HVD230 CAN Board** no modification needed
* **MPU6050 I2C:** `SDA: GPIO 8` | `SCL: GPIO 9`
* **Serial Interface:** USB Serial running at 1,000,000 baud.

## Power
A power supply was bought that outputs 5 Volts at 5 Amps through type-C. This was crucial as the pi was undervolting and crashing. A active cooler was also acquired as the pi was reaching sustained 90 degrees Celsius. With the cooler temps stay under 60 degrees Celsius under sustained heavy loads.

The ESP32-S3 can be powered by Pi through the USB cable that is already used for data. Alternatively another USB cable can be used, but plug that in first.

## Configuration

The network stack (Wi-Fi AP, WebSockets, TCP, and UDP) is disabled by default to conserve resources and keep the FreeRTOS scheduler clean.

You can toggle the network stack compilation via the `platformio.ini` file using the `ENABLE_NETWORK` build flag:

```ini
build_flags = 
    -D ENABLE_NETWORK=0  ; Set to 1 to compile and run the network stack
```

## ESP API

Upstream control systems interface with the ESP32-S3 by sending rigid 10 byte payloads. If the respons is through USB the esp responds by immediately sending an ACK (20 bytes) or NACK (10 bytes).

| Command ID | Action | Parameters |
| --- | --- | --- |
| `1` | Auto-Calibrate | None |
| `2` | Recenter | None |
| `3` | Test Sequence | None |
| `4` | Move (Speed) | Pitch, Roll, Yaw speeds |
| `5` | Move (Position) | Pitch, Roll, Yaw angles, Time (sec) |
	
	
## Documentation

This README covers the high-level overview. Details live in three companion files:

| File | Covers | Start here if you're... |
|---|---|---|
| [`esp-api.md`](./esp-api.md) | The Pi ↔ ESP32 wire protocol — the 10-byte command struct, checksum, and 20-byte ACK/NACK over USB serial | writing a client (Python/MATLAB/etc.) that talks to the ESP32 |
| [`esp-internals.md`](./esp-internals.md) | What happens inside the ESP32 — FreeRTOS task layout, the IMU, the optional network stack (Wi-Fi AP/WebSocket/TCP/UDP), and the reverse-engineered ESP32 ↔ Ronin RS2 DJI CAN protocol | modifying or debugging the firmware itself |
| [`pi-overview.md`](./pi-overview.md) | The Raspberry Pi side — file overview, SSH/VNC access, and running the vision/control stack | setting up or working on the Pi |

## Disclaimer
The whole project was done on machines that ran Linux as the OS (mint and fedora). As a result the terminal commands are for Linux and might be different if using a different OS. For WindowsOS the main differences will be around USB ports, with the potentially biggest headache being Line Endings (CRLF vs LF), ensure VS Code is using LF.

---
```

```
---

## TODO

- [ ] Add Matlab scripts as examples
- [ ] add/collect timing of full system (camera recongition -> movement)
- [ ] create wiring diagram


### Documentation

- limitations of hardware and software:
	+ camera does 30 fps currently, can apparently do 60fps at lower quality, haven't explored that yet.


Possible updates/improvements:
 - update udp package processing to discard old pacakages and only process the newest one.