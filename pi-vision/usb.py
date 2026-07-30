"""
Binary-framed serial communication with the ESP32-S3 translator.
Matches exactly with the 10-byte C++ GimbalCommand struct.
"""

import struct
import serial
from dataclasses import dataclass

import config

@dataclass
class GimbalCommand:
    start_byte: int
    cmd_id: int
    pitch: int
    roll: int
    yaw: int
    time: int
    checksum: int = 0

    def pack(self) -> bytes:
        """Serializes the object into a binary byte string matching the C++ struct."""
        # Pack everything except the checksum first: <BBhhhB (8 bytes total)
        # < : little endian
        # B : uint8_t
        # h : int16_t
        partial_payload = struct.pack(
            '<BBhhhB',
            self.start_byte,
            self.cmd_id,
            self.pitch,
            self.roll,
            self.yaw,
            self.time
        )
        
        # C++ checksum ignores the start byte (index 0) and sums the rest modulo 256
        self.checksum = sum(partial_payload[1:]) % 256
        
        # Append the checksum byte
        return partial_payload + struct.pack('<B', self.checksum)


class GimbalLink:
    def __init__(self, port=config.SERIAL_PORT, baud=config.SERIAL_BAUD):
        self.ser = serial.Serial(port, baud, timeout=config.SERIAL_TIMEOUT)

    def send_speeds(self, pan_speed, tilt_speed):
        """
        Takes the speed dictionary from control.py and packs it into the 
        10-byte move speed command (cmd_id = 4) for the ESP32-S3.
        """
        # Cast floats to integers to match C++ int16_t struct expectation
        pitch = int(tilt_speed)
        yaw = int(pan_speed)
        roll = 0

        cmd = GimbalCommand(
            start_byte=0xFF, # Matches C++ sync byte expectation
            cmd_id=0x04,     # 4 = sendMoveSpeedCommand
            pitch=pitch,
            roll=roll,
            yaw=yaw,
            time=0
        )
	# print(f"cmd === {cmd}")
        frame = cmd.pack()
        # print(f"frame== {frame}")
        self.ser.write(frame)

    def close(self):
        if self.ser and self.ser.is_open:
            self.ser.close()
