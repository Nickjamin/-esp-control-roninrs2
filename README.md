
# DJI Ronin RS 2 Tracking Controller

## Overview

This repository contains the ESP32-S3 firmware serving as the hardware bridge for a computer vision tracking proof-of-concept. The system is designed to translate high-level targeting data—specifically from a headless Raspberry Pi 5 running ArUco marker tracking scripts—into proprietary CAN bus commands to drive a DJI Ronin RS 2 gimbal.

## System Architecture

* **MCU:** ESP32-S3 operating a FreeRTOS environment for deterministic task scheduling (CAN RX, Control Loop, Feedback).
* **Vision Processing (External):** Headless Raspberry Pi 5.
* **Gimbal Interface:** DJI CAN protocol implementation (`gimbal.cpp`, `crc.cpp`) handling frame construction, hardware calibration, and proprietary motion commands.
* **IMU Feedback:** Local MPU6050 (via I2C) for secondary attitude feedback.
* **Build System:** PlatformIO.

## Hardware Setup

* **ESP32-S3 CAN Transceiver:** `TX: GPIO 5` | `RX: GPIO 4` (1Mbps baud rate)
* **MPU6050 I2C:** `SDA: GPIO 8` | `SCL: GPIO 9`
* **Serial Interface:** USB Serial running at 1,000,000 baud.

## Configuration

The network stack (Wi-Fi AP, WebSockets, TCP, and UDP) is disabled by default to conserve resources and keep the FreeRTOS scheduler clean.

You can toggle the network stack compilation via the `platformio.ini` file using the `ENABLE_NETWORK` build flag:

```ini
build_flags = 
    -D ENABLE_NETWORK=0  ; Set to 1 to compile and run the network stack

```

## External Command Protocol

Upstream control systems interface with the ESP32-S3 by sending defined 19-26 byte payloads.

| Command ID | Action | Parameters |
| --- | --- | --- |
| `1` | Auto-Calibrate | None |
| `2` | Recenter | None |
| `3` | Test Sequence | None |
| `4` | Move (Speed) | Pitch, Roll, Yaw speeds |
| `5` | Move (Position) | Pitch, Roll, Yaw angles, Time (sec) |

---

## TODO

- [ ] Add Matlab scripts as examples
- [ ] update with pi code


