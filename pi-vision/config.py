"""
Central configuration for the Leonardo gimbal tracking stack.
Edit these values to tune behaviour without touching the other modules.

Units: KP, KD, MAX_SPEED_DEG_S, and DEAD_ZONE are all real physical
degrees (or degrees/sec) - not the ESP/gimbal wire protocol's tenths-of-a-
degree units. The Pi -> ESP conversion factor lives in usb.py
(DEG_TO_TENTHS), not here, so these numbers keep meaning what their names
say they mean. See esp-internals.md's "Units" section for the ESP side.
"""

# --- Vision subprocess ---
VISION_SCRIPT = "vision.py"
VISION_PYTHON = "python3"
VISION_MARKER_SIZE = "50" # Update to physical marker size in mm

# --- Control loop ---
# Proportional derivative gain: degrees/sec of joint speed
KP = 10
KD = 0.2
MAX_SPEED_DEG_S = 360.0   # clamp so we never slam the gimbal
DEAD_ZONE = 10.0          # ignore offsets smaller than this, avoids jitter

# --- USB / serial ---
SERIAL_PORT = "/dev/ttyACM0"   # check with `ls /dev/tty*` on the Pi
SERIAL_BAUD = 1000000
SERIAL_TIMEOUT = 0.1
