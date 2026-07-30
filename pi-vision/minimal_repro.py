#!/usr/bin/env python3
"""Minimal repro: picamera2 + cv2 window, one frame only, print after each step."""
import cv2
print("cv2 imported", flush=True)

from picamera2 import Picamera2
print("picamera2 imported", flush=True)

picam2 = Picamera2()
print("Picamera2() created", flush=True)

config = picam2.create_video_configuration(main={"size": (1280, 960), "format": "RGB888"})
picam2.configure(config)
print("configured", flush=True)

picam2.start()
print("started", flush=True)

import time
time.sleep(1)

frame = picam2.capture_array()
print(f"captured frame, shape={frame.shape}", flush=True)

cv2.namedWindow("test", cv2.WINDOW_NORMAL)
print("window created", flush=True)

cv2.imshow("test", frame)
print("imshow called", flush=True)

cv2.waitKey(0)
print("waitKey returned", flush=True)

picam2.stop()
print("done", flush=True)

