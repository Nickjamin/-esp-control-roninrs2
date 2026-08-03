"""
Converts marker 3D position (vision.py's solvePnP tvec output, in mm)
into per-joint angular speed commands for the gimbal, in real degrees/sec
(usb.py handles converting this to the wire protocol's units).

x, y are already offsets from the camera's optical axis (x=0, y=0 is
dead center) - no frame-center subtraction needed, unlike a raw
pixel-coordinate approach.

Offsets smaller than dead_zone produce zero output, not a reduced-or-
sign-flipped one - the dead zone exists to hold the gimbal still near the
target, not to nudge it around inside the zone.
"""

import config
import math
import time

class AxisController:
    def __init__(self, kp, kd, dead_zone, max_speed):
        self.kp = kp
        self.kd = kd
        self.dead_zone = dead_zone
        self.max_speed = max_speed
        self.prev_offset = 0.0
        self.prev_time = None

    def update(self, offset):
        now = time.monotonic()
        if self.prev_time is None:      # first time, store data for derivative
            self.prev_time = now
            self.prev_offset = offset
            return 0.0

        dt = now - self.prev_time
        dt = max(0.002, min(dt, 0.2))   # ignore anything faster than 500Hz or lower than 5Hz
        self.prev_time = now

        derivative = (offset - self.prev_offset) / dt
        self.prev_offset = offset

        if abs(offset) < self.dead_zone:
            ramped = 0.0
        else:
            ramped = offset - math.copysign(self.dead_zone, offset)

        speed = self.kp * ramped + self.kd * derivative
        return max(-self.max_speed, min(self.max_speed, speed))

    def reset(self):
        self.prev_offset = 0.0
        self.prev_time = None

class GimbalController:
    def __init__(self):
        self.pan = AxisController(config.KP, config.KD, config.DEAD_ZONE, config.MAX_SPEED_DEG_S)    
        self.tilt = AxisController(config.KP, config.KD, config.DEAD_ZONE, config.MAX_SPEED_DEG_S)


    def compute_speeds(self, offset_x, offset_y, z=None):
        return self.pan.update(offset_x), self.tilt.update(-offset_y)

    def reset(self):
        self.pan.reset()
        self.tilt.reset()
