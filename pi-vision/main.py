"""
Orchestrates the tracking loop:

vision.py (subprocess, JSON-per-line on stdout)
    -> control.py (offset -> joint speeds)
    -> usb.py (binary frame -> ESP32-S3)
"""

import json
import subprocess
import sys
import signal

import config
import control
from usb import GimbalLink


def main():
    vision_proc = subprocess.Popen(
        [
            config.VISION_PYTHON, 
            config.VISION_SCRIPT, 
            "--marker-size", config.VISION_MARKER_SIZE
        ],
        stdout=subprocess.PIPE,
        #stderr=subprocess.PIPE,
        text=True,
        bufsize=1,  
    )

    link = GimbalLink()
    gimbal_control = control.GimbalController()

    def shutdown(signum=None, frame=None):
        print("Shutting down...")
        vision_proc.terminate()
        link.close()
        if signum is not None:
            sys.exit(0)

    signal.signal(signal.SIGINT, shutdown)
    signal.signal(signal.SIGTERM, shutdown)

    try:
        for line in vision_proc.stdout:
            line = line.strip()
            if not line:
                continue

            try:
                data = json.loads(line)
            except json.JSONDecodeError:
                print(f"Bad JSON line, skipping: {line!r}", file=sys.stderr)
                continue

            x, y = data.get("x"), data.get("y")
            if x is None or y is None:
                gimbal_control.reset()
                continue

            pan_speed, tilt_speed = gimbal_control.compute_speeds(x, y)
            link.send_speeds(pan_speed, tilt_speed)

    finally:
        shutdown()


if __name__ == "__main__":
    main()
