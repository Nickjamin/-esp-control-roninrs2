"""
Orchestrates the tracking loop:

vision.py (subprocess, one JSON line per frame on stdout - x/y/z are null
    when no marker is currently tracked, rather than staying silent)
    -> control.py (offset -> joint speeds, PD control with a proper
       zero-output dead zone)
    -> usb.py (binary frame -> ESP32-S3, converts real degrees/sec to the
       wire protocol's tenths-of-a-degree/sec)

If a line comes through with x/y null, the gimbal is explicitly sent a
zero-speed command and the controller's PD state is reset - it does not
keep running at its last commanded speed while tracking is lost.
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
                link.send_speeds(0, 0)
                continue

            pan_speed, tilt_speed = gimbal_control.compute_speeds(x, y)
            link.send_speeds(pan_speed, tilt_speed)

    finally:
        shutdown()


if __name__ == "__main__":
    main()
