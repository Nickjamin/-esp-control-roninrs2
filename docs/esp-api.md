# ESP API

## Package Structure
The core thing here is the the package structure. If the esp receives anything that doesn't match this it will ignore it. For the commands that don't need provide/need all the bytes use 0x00.

| Byte Number | Value | Byte Type | Name | Comment |
|-|-|-|-|-|
| 0 | 0xFF | uint8_t | start byte | Signifies the start of a package, very important |
| 1 | - | uint8_t  |cmd ID | Will change depending in what command is being sent (see table below) |
| 2 - 3 | - | int16_t | pitch / y-axis / tilt | |
| 4 - 5 | - | int16_t | roll | rarely used |
| 6 - 7 | - | int16_t | yaw / x-axis / pan | |
| 8 | - | uint8_t | time | is needed for move commands, otherwise doesn't matter
| 9 | - | uint8_t | checksum | this will be checked by the esp to validate the package, if it doesn't match the package will be ignored |

### Command ID Table

| Number | Command type | Comment |
|-|-|-|
| 1 | auto-calibrate | should be run the first time the gimbal payload is adjusted |
| 2 | recenter | the gimbal recenters itself automatically when powered on as well |
| 3 | test packet | used initially for testing, esp sends a simple, preset move command |
| 4 | speed | main command to use for control from a camera, max joint speed is 360 degrees per second |
| 5 | move (to a set joint position) | not recommended as the gimbal will do internal calculations that introduce lag and will result in slightly different responses |

### Checksum
A simple checksum is used to check the packages for errors. The checksum is calculated before being sent, and then calculated at the end again, if they don't match then the package is seen as corrupted and ignored.
To calculate the checksum ignore the starting byte and sum the remaining payload bytes by modulo 256.

### Baud rate 
The esp is set to a baud rate of 1,000,000. 

### Little Endian
The 16 bit integers must be packed using little endian.

### Telemetry Response (ACK & NACK)
After receiving a package the esp will immediately send a response. If the package was valid (checksums match) then it will respond with a 20 byte response including the current known position of the gimbal. If the package was corrupt then it drops it and responds and 10 byte package filled with zero. The ACK NACK are currently only implemented for USB packages.

| byte number | value | byte type | name | comment |
|-|-|-|-|-|
|0| |0xFE | uint8_t | start byte  | |
|1 - 2 | | int16_t|ax | IMU acceleration x axis | 
|3 - 4| | int16_t | ay | IMU acceleration y-axis |
|5 - 6 | | int16_t | az | IMU acceleration z-axis | 
|7 - 8 | | int16_t | gx | IMU gyro x-axis | 
| 9 - 10 | | int16_t |gy | IMU gyro y-axis | 
| 11 - 12 | | int16_t | gz | IMU gyro z-axis |
| 13 - 14 | | int16_t | Attitude Pitch | from gimbal, slow updates at 5Hz |
| 15 - 16 | | int16_t | Attitude Roll | from gimbal, slow updates at 5Hz |
| 17 - 18 | | int16_t | Attitude Yaw | from gimbal, slow updates at 5Hz |
| 19 | | uint8_t | Checksum | calculated same as the other checksum |

## Units

When dealing with positions or joing anlges pitch/roll/yaw are tenths-of-a-degree.
Otherwise when dealing with speed the units are tenths-of-a-degree-per-second.
For example, 35° is stored as 350, 174.3° is stored as 1743. The ESP never does any conversion. 


## Useful Commands

```
# to find the name of the device that was plugged in
dmesg | tail -20

# lists all devices currently plugged in (* is a wild card)
ls /dev/tty*
ls /dev/ttyACM*
ls /dev/ttyUSB*
```

### Python Example
for a full example see usb.py in the pi-vision folder

### MATLAB Example
for a full example see ...