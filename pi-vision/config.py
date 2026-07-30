"""
Central configuration for the Leonardo gimbal tracking stack.
Edit these values to tune behaviour without touching the other modules.
"""

# --- Vision subprocess ---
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

# --- Joint IDs (must match ESP32-S3 firmware mapping) ---
JOINT_PAN = 1
JOINT_TILT = 2

# --- USB / serial ---
SERIAL_PORT = "/dev/ttyACM0"   # check with `ls /dev/tty*` on the Pi
SERIAL_BAUD = 1000000
SERIAL_TIMEOUT = 0.1
