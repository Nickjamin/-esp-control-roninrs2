# ESP32-S3 Firmware Internals

This is the companion to `esp-api.md`. `esp-api.md` documents the **Pi ↔ ESP32** wire
protocol (the 10-byte command / 20-byte telemetry interface). This file documents what
happens *inside* the ESP32 once it receives a command — the FreeRTOS task layout and the
**ESP32 ↔ Ronin RS2** CAN protocol in `gimbal.cpp` / `crc.cpp`. (full official documentation of the DJI RS SDK can be found at https://www.dji.com/uk/rs-sdk)

## Build & Flash

Build system is PlatformIO, config lives in `platformio.ini` at the repo root. Breakdown
of the important parts:

```ini
[env:freenove_esp32_s3_wroom]
platform = espressif32
board = freenove_esp32_s3_wroom
framework = arduino
monitor_speed = 115200
```

Standard PlatformIO env for the Freenove ESP32-S3-WROOM board, Arduino framework.
`monitor_speed` only sets the baud rate `pio device monitor` opens at — see the note
below on why that matters.

```ini
lib_compat_mode = strict
lib_ldf_mode = chain
lib_deps = 
    ESP32Async/ESPAsyncWebServer @ ^3.6.0
    bblanchon/ArduinoJson
    handmade0octopus/ESP32-TWAI-CAN
    adafruit/Adafruit MPU6050
    adafruit/Adafruit Unified Sensor
```

- `lib_compat_mode = strict` — refuses to link a library against an incompatible
  platform/framework rather than silently trying anyway.
- `lib_ldf_mode = chain` — the Library Dependency Finder follows `#include`s
  recursively through the whole chain (needed here since e.g.
  `ESPAsyncWebServer` pulls in `AsyncTCP`, which PlatformIO wouldn't find if it
  only scanned `main.cpp`'s top-level includes).
- Five libraries, two groups by what they're for:
  - **Always needed:** `handmade0octopus/ESP32-TWAI-CAN` (the CAN driver
    `gimbal.cpp` is built on — TWAI is the ESP32's built-in CAN controller
    peripheral), `adafruit/Adafruit MPU6050` + `adafruit/Adafruit Unified Sensor`
    (the IMU driver `imu.cpp` uses).
  - **Only needed if `ENABLE_NETWORK=1`:** `ESP32Async/ESPAsyncWebServer`
    (async web server + WebSocket, `ws.cpp`), `bblanchon/ArduinoJson` (parses/
    builds the JSON WebSocket messages in `ws.cpp`).

```ini
board_build.filesystem = littlefs
```

Tells the build to format the ESP32's SPIFFS/LittleFS partition as LittleFS. This
is what `ws.cpp`'s `LittleFS.begin()` mounts, and what `server.serveStatic("/",
LittleFS, "/")` serves `index.html` from — i.e. the static files for the web
control UI, if you're running one. **This setting alone doesn't put any files on
the device** — see "Flashing the filesystem" below. Irrelevant if
`ENABLE_NETWORK=0`.

```ini
monitor_filters = 
    esp32_exception_decoder
```

Post-processes crash output from `pio device monitor` — turns raw backtrace
addresses into actual function names/line numbers when the firmware panics,
instead of a wall of hex.

```ini
build_flags =
    -D ARDUINO_USB_MODE=1           ; Enables the Hardware CDC/JTAG peripheral
    -D ARDUINO_USB_CDC_ON_BOOT=0    ; Keeps standard 'Serial' mapped to the UART chip
    ; the above flags need to be set explicitly for USB Serial
    -D ENABLE_NETWORK=0             ; Set to 1 to compile and run the network stack
```

- `ARDUINO_USB_MODE=1` + `ARDUINO_USB_CDC_ON_BOOT=0` together are what make the
  board expose **two separate serial channels** instead of one — this trips
  people up, so worth spelling out:
  - `Serial` (the plain UART, `Serial.begin(115200)` in `main.cpp`) — debug
    logging only (`Serial.println(...)` calls scattered through `gimbal.cpp`,
    `tcp.cpp`, etc). This is what `pio device monitor` shows you, at the
    `monitor_speed` of 115200 set above.
  - `USBSerial` (native USB CDC, `USBSerial.begin(1000000)` in `main.cpp`) —
    the actual 10-byte-command / 20-byte-ACK binary protocol documented in
    `esp-api.md`, running at 1,000,000 baud. **`pio device monitor` will not
    show you anything happening on this channel** — if you're wondering why the
    serial monitor stays silent while your Python/MATLAB script is sending
    commands, this is why; you're watching the wrong port/baud.
- `ENABLE_NETWORK` — 0 compiles out `ap.cpp`/`ws.cpp`/`tcp.cpp`/`udp.cpp`
  entirely (see `#if ENABLE_NETWORK` guards in `main.cpp`). Set to 1 if you want
  the Wi-Fi AP, the web UI/WebSocket, or TCP/UDP command input — see the Network
  stack section above for what each of those actually does once enabled.

### Flashing

Three separate PlatformIO targets, easy to mix up:

| What | CLI | GUI (PlatformIO extension) |
|---|---|---|
| Build only | `pio run` | checkmark icon |
| Flash firmware | `pio run -t upload` | right-arrow icon |
| Flash the LittleFS filesystem (`data/` folder → `index.html` etc.) | `pio run -t uploadfs` | "Upload Filesystem Image" under Project Tasks |
| Open serial monitor | `pio device monitor` | plug icon |

The filesystem image (`uploadfs`) is a **separate upload from the firmware** and is
easy to forget — if `ENABLE_NETWORK=1` and you've never run it (or just wiped the
partition), `ws.cpp`'s `LittleFS.begin()` will fail to mount or `index.html` will
404, even though the firmware itself flashed and boots fine.

If both the Pi (if plugged in for testing) and the ESP32 are connected over USB at
the same time, PlatformIO can pick the wrong port. Use `ls /dev/tty*` /
`dmesg | tail -20` (see `pi-overview.md`) to confirm which device node is the
ESP32, and set `upload_port` / `monitor_port` explicitly in `platformio.ini` if
autodetection keeps guessing wrong.

## Task Architecture

Set up in `main.cpp::setup()`, all pinned to specific cores:

| Task | Core | Priority | Rate | Does |
|---|---|---|---|---|
| `canRxTask` | 1 | 3 (highest) | as fast as frames arrive | `readDjiResponse()` — blocks on `ESP32Can.readFrame(..., portMAX_DELAY)` |
| `controlLoopTask` | 1 | 2 | 5 ms (200 Hz) | `handleUSB()`, then requests attitude (and joint angles, if networked) from the gimbal |
| `feedbackTask` | 0 | 1 | 5 ms (200 Hz) | `readIMU()` — gets realtime acceleration and gyroscope data |
| `telemetryTask` (only if `ENABLE_NETWORK`) | 0 | 1 | 50 ms (20 Hz) | drains TCP/UDP, pushes telemetry out over the network |

Two mutexes guard shared state: `telemetryMutex` (gimbal attitude/joint data) and
`imuMutex` (accel/gyro data). Both are created once in `setup()`.

Note the asymmetry in `controlLoopTask`: without networking it always polls attitude
only; with networking it alternates joint-angle and attitude requests every cycle
(`requestToggle`). So **joint angle telemetry is only ever populated if `ENABLE_NETWORK`
is on** — worth knowing if you're debugging why `currentTelemetry.joints_updated` never
flips true on a headless build.

`loop()` itself does nothing but idle — everything runs in the FreeRTOS tasks above.

## IMU (`imu.cpp`)

MPU6050 over I2C via the Adafruit `Adafruit_MPU6050` / `Adafruit_Sensor` libraries
(`SDA: GPIO 8`, `SCL: GPIO 9` per the README). `initIMU()` sets accelerometer range to
±4G, gyro range to ±500°/s, filter bandwidth 184 Hz.

**If the sensor isn't detected** (not attached, bad wiring, or the ESP32 probes it
before it's finished powering up): `mpu.begin()` returns false, `initIMU()` logs
`"MPU6050 not detected"` and returns immediately — `setAccelerometerRange` /
`setGyroRange` / `setFilterBandwidth` never run, and there's no retry. `setup()`
itself carries on fine (this doesn't block the rest of the board), but
`feedbackTask` keeps calling `readIMU()` at 200 Hz regardless, which keeps hitting
an MPU6050 object that was never successfully initialized — behavior at that point
depends on how the Adafruit library/`Wire` handle reads against a device that
never `begin()`'d successfully, and isn't something this review checked.

If you're regularly developing/testing without the IMU physically attached, or want
defined behavior instead of undefined I2C reads against a dead sensor, a small
change makes this predictable:

```cpp
// imu.h
extern bool imuAvailable;

// imu.cpp
bool imuAvailable = false;

void initIMU(){
    Wire.begin(SDA_pin, SCL_pin);
    for (int attempt = 0; attempt < 3 && !imuAvailable; attempt++) {
        imuAvailable = mpu.begin();
        if (!imuAvailable) delay(200);   // give the sensor a moment on cold boot
    }
    if (!imuAvailable) {
        Serial.println("MPU6050 not detected after 3 attempts - continuing without IMU");
        return;
    }
    mpu.setAccelerometerRange(MPU6050_RANGE_4_G);
    mpu.setGyroRange(MPU6050_RANGE_500_DEG);
    mpu.setFilterBandwidth(MPU6050_BAND_184_HZ);
    Serial.println("MPU6050 ready");
}

void readIMU(){
    if (!imuAvailable) return;   // skip I2C traffic if never detected
    sensors_event_t a, g, temp;
    mpu.getEvent(&a, &g, &temp);
    // ... unchanged from here
}
```

This buys three things: a couple of retries in case the sensor just hadn't
finished powering up yet, no more spamming a dead I2C bus 200 times a second if
it's genuinely absent, and `imuData` stays at its untouched (zeroed) default
instead of whatever an unchecked read against an unbegun sensor happens to
return — so the IMU fields in the USB ACK come back predictably as `0` rather
than undefined, which is at least easy to recognize as "no sensor" on the Pi
side. Not applied to the code as of this review — worth doing if the IMU being
absent is a real scenario for you rather than a wiring fault to fix.

`readIMU()` runs on `feedbackTask` at 200 Hz, reads one `sensors_event_t` from the MPU6050,
and writes into `imuData` under `imuMutex`:

- `ax, ay, az` — cast **directly** from `a.acceleration.x/y/z` (m/s², a float) to
  `int16_t`. The value is scaled by 10 so that the (word for accuracy?) is kept to 0.1 detail. (This needs better wording)
- `gx, gy, gz` — `gyro (rad/s) * 57.2958 * 10.0` → tenths-of-a-degree-per-second, cast to
  `int16_t`. The sign may be flipped depending on the pyshical orientation of sensor. This may need updating if the sensor is mounted differently. 
- `timestamp = micros()`.


## Network stack (`ap.cpp`, `ws.cpp`, `tcp.cpp`, `udp.cpp`)

Compiled in only when `ENABLE_NETWORK=1`. Four pieces, all funneling into the same
`sendXCommand()` functions in `gimbal.cpp`:

**`ap.cpp` — Wi-Fi access point.** SSID `Ronin_Gimbal_AP`, password `12345678` (both
hardcoded — worth pulling into a config header if this is ever used outside a bench
setup). Logs client connect/disconnect MAC addresses via `WiFi.onEvent`.

**`ws.cpp` — WebSocket + web server, port 80.** Serves static files from LittleFS
(`index.html` default), exposes `GET /heap` (free heap as plain text, useful for testing connection), and a WebSocket at
`/ws`. Incoming WS messages are JSON:
- `{"action": "recenter" | "calibrate" | "test"}` → dispatches directly to the matching
  `send*Command()`.
- `{"time": ..., "pitch": ..., "roll": ..., "yaw": ...}` → `sendMoveJointCommand()`.
- `{"pitch": ..., "roll": ..., "yaw": ...}` (no `"time"`) → `sendMoveSpeedCommand()`.

`sendGimbalTelemetry()` (called from `telemetryTask`, see task table above) pushes
current joint/attitude angles back out to all connected WS clients as JSON, at 20 Hz —
this is the only outbound telemetry path; TCP/UDP are inbound-only.

**`tcp.cpp` — port 5000.** Single-client only (a second connection attempt is accepted
then immediately dropped). Reads the same 10-byte command struct/checksum as USB
(`start_byte, cmd_id, pitch, roll, yaw, time, checksum`) and dispatches identically.
Caps processing to 3 packets per `handleTCP()` call so a backlog can't starve the rest of
`telemetryTask`. Has a commented-out 1-second watchdog that would auto-zero the gimbal
speed if the client stops sending — currently disabled. All TCP/UDP commands are handled at 20 Hz and all USB commands run at 200 Hz. 

**`udp.cpp` — port 5050.** Same 10-byte struct, validated by sync byte (`0xFF`) plus
checksum. The `while` loop currently processes
every complete packet found in the buffer in arrival order.
For speed commands specifically this means stale intermediate values still get sent to
the gimbal over CAN before the latest one takes effect. This is not ideal and worthy of updating if UDP is going to be used a lot.

In `tcp.cpp` sendGimbalJointPosition() and sendGimbalAttitudePosition() are leftover commands before the telemety was updated.

## The ESP ↔ Gimbal Protocol (DJI CAN / CmdSet 0x0E)

This is the part with no documentation anywhere else. The Ronin RS2 speaks a
DJI-proprietary framed protocol over CAN. `gimbal.cpp` builds and parses these frames;
`crc.cpp` provides the two checksums the protocol requires. These are straight from the example codes from the DJI RS SDK Documentation.

**CAN bus:** 1 Mbps, `TX: GPIO 5`, `RX: GPIO 4` (matches README hardware table).
**Outbound CAN ID** (ESP → gimbal): `0x223`. **Inbound CAN ID** (gimbal → ESP): `0x222`.
A single logical frame is chunked into 8-byte CAN payloads and sent as consecutive CAN
messages (`sendDjiFrame`); `readDjiResponse` reassembles inbound CAN messages back into
frames byte-by-byte.

### Frame layout

|Bytes|Content|Comment|
|-|-|-|
|[0]   |   0xAA            |  SOF (start of frame)|
|[1-2]   | length (uint16_t)  | total frame length, this field included|
|[3]     | CmdType          | bit 5 set = "reply" frame, clear = "command" frame|                            (0x03 used for all outbound commands = "reply required")|
|[4]      |Encryption        |always 0x00|
|[5-7]    |Reserved          |always 0x00|
|[8-9]    |Seq num (uint16_t)  |packetSeqNum, incremented per send|
|[10-11]  |CRC16 (uint16_t)    |over bytes [0:10)|
|[12]     |CmdSet            |0x0E for all gimbal RS2 commands used here|
|[13]     |CmdID             |see command table below|
|[14..]   |CmdData           |command-specific payload|
|[len-4:] |CRC32 (uint32_t)    |over bytes [0 : len-4)|

The whole project uses little endian.

Both CRCs are calculated and written into the buffer by `sendDjiFrame()` right before
transmission — the placeholder zero bytes in each command's packet literal get
overwritten, so their initial value doesn't matter.

`dji_crc16_init()` and `dji_crc32_init()` both seed from the same-looking magic constant
`0x3aa3` (one as a 16-bit value, one zero-extended to 32-bit). These values are from the official DJI RS SDK.

### Command table (CmdSet 0x0E)

| CmdID | Function | CmdData | Notes |
|---|---|---|---|
| `0x00` | Move (position) | yaw, roll, pitch (i16 LE each) + control byte `0x01` + `time_sec` (u8) | 10-byte data segment. `sendMoveJointCommand()`. README calls this "not recommended" — internal gimbal calculation introduces lag. |
| `0x01` | Move (speed) | yaw, roll, pitch speed (i16 LE each) + control byte `0x88` + 1 reserved `0x00` byte | 10-byte data segment for parity with above, but the last byte is unused padding (no time field needed for a speed command). `sendMoveSpeedCommand()` — this is the one `usb.cpp` calls for cmd_id 4. |
| `0x02` | Request angles | `0x02` = joint angles, `0x01` = attitude angle | Reply comes back async via `readDjiResponse()`, not a direct return value. |
| `0x07` | Start/stop parameter push | `0x01` = start, `0x02` = stop | **Unused** — gimbal caps unsolicited push at 1 Hz, too slow to be useful. Kept in code for reference. |
| `0x0E` | Recenter | `0xFE` (keep current mode), `0x01` | `sendRecenterCommand()`. |
| `0x0F` | Auto-calibrate | `0x00, 0x01, 0x01` | `sendAutoCalibrationCommand()`. Should be run once per payload change per README. |

### Receiving frames (`readDjiResponse`)

Runs in a tight loop on `canRxTask`. For each byte of each inbound CAN frame on ID
`0x222`:

1. Hunt for SOF (`0xAA`) if not currently mid-frame.
2. Once `length` is known (bytes 1-2), sanity check it's in `[12, sizeof(rxBuffer)]`.
3. Once 12 bytes are buffered, validate the header CRC16. A mismatch means the `0xAA`
   was actually data, not a real SOF — `shiftBufferToNextSOF()` slides the buffer to the
   next `0xAA` byte rather than discarding everything, so a lucky false-positive sync
   byte doesn't cost a whole frame.
4. Once the full frame is buffered, validate CRC32. A stale/half-received frame is
   dropped after 20 ms with no new bytes (`lastRxTime` check at the top of the function).

Two kinds of validated frames are handled, distinguished by bit 5 of the CmdType byte
(`rxBuffer[3]`):

- **Reply frame** (bit 5 set) — response to `requestGimbalJointAngles()` /
  `requestGimbalAttitudeAngle()`. `rxBuffer[14]` is a return/error code (non-zero logged
  as an error). For CmdSet 0x0E / CmdID 0x02, `rxBuffer[15]` says whether this is joint
  (`0x02`) or attitude (`0x01`) data, and yaw/roll/pitch (i16 LE) follow at bytes 16-17,
  18-19, 20-21.
- **Command frame** (bit 5 clear) — the gimbal's own unsolicited parameter push, CmdSet
  0x0E / CmdID `0x08` (note: different CmdID than the 0x07 start/stop control — 0x07
  toggles the push, 0x08 is the actual push payload). Byte 14 is a control byte whose bit
  0 flags "angle data valid." When set, it carries **both** attitude (bytes 15-20) and
  joint (bytes 21-26) angles in the same frame, unlike a polled reply which only carries
  whichever one you asked for.

Either way, results are written into the shared `currentTelemetry` struct under
`telemetryMutex`, and `usb.cpp::processData()` reads it back out (non-blockingly, via
`xSemaphoreTake(telemetryMutex, 0)`) when assembling the ACK to send to the Pi.

### Units

No scaling is applied to the raw `int16_t` values coming from or going to the gimbal. 10° is stored as 100, this means 0.5° is stored as 5. The decision was made so that the least amount of conversions take place. The esp recives commands from an external source using binary packages and that is the best way to transmit data without losing info, the esp keeps the data in the same data type and packages it for the gimbal still using the same data type (structure).