#!/usr/bin/env python3
"""
vision.py

Headless ArUco marker tracking on a Raspberry Pi 5 with the ZeroCam Fisheye
(OV5647), using a fisheye calibration produced by calibrate.py. Derived from
track_aruco.py, with the interactive window/visuals stripped out (still
present in the source, commented out) so it can run as a subprocess piping
JSON to stdout - see main.py, which spawns this via config.VISION_SCRIPT.

Not meant to be run interactively. If you want a live camera window with FPS/
offset overlay for debugging, use track_aruco.py instead.

Usage (normally invoked by main.py, not run directly):
    python3 vision.py
    python3 vision.py --marker-size 50      # enables pose estimation (mm)
    python3 vision.py --no-undistort        # skip undistortion (raw fisheye view)

Output:
    One JSON object per line on stdout, every frame. If a marker was
    detected and pose-estimated: {"id": 3, "x": 12.34, "y": -5.67,
    "z": 402.1, "timestamp": 1234567.89} - x/y/z are the solvePnP
    translation vector in mm, relative to the camera's optical axis (x=0,
    y=0 is dead center). If no marker was found this frame: {"id": null,
    "x": null, "y": null, "z": null, "timestamp": 1234567.89} - main.py
    uses this to detect lost tracking and stop the gimbal, rather than
    inferring it from silence on the pipe.

Notes:
    - Dictionary is DICT_4X4_50 by default, matching what's already printed.
    - Undistortion maps are precomputed once at startup (cv2.fisheye.
      initUndistortRectifyMap) and reused every frame via cv2.remap, which
      is much cheaper per-frame than calling undistort directly each loop.
    - Pose estimation (--marker-size) uses solvePnP against the UNDISTORTED,
      rectified camera matrix - so it's only meaningful if undistortion is
      enabled (the default).
"""

import argparse
import time

import cv2
import numpy as np
from picamera2 import Picamera2
import json
import logging
import sys

logging.basicConfig(
    stream=sys.stderr,
    level=logging.INFO,
    format="[%(levelname)s] %(message)s"
)

def parse_args():
    p = argparse.ArgumentParser(description="Live ArUco tracking")
    p.add_argument("--calibration", type=str, default="fisheye_calibration.npz",
                    help="Path to calibration file from calibrate.py")
    p.add_argument("--dict", type=str, default="DICT_4X4_50",
                    help="ArUco dictionary name (default: DICT_4X4_50)")
    p.add_argument("--marker-size", type=float, default=None,
                    help="Physical marker side length in mm. If set, enables "
                         "pose estimation (translation + rotation) per marker.")
    p.add_argument("--width", type=int, default=1280, help="Capture width")
    p.add_argument("--height", type=int, default=960, help="Capture height")
    p.add_argument("--no-undistort", action="store_true",
                    help="Skip undistortion (raw fisheye frame). Disables pose estimation.")
    p.add_argument("--balance", type=float, default=0.0,
                    help="Fisheye undistortion balance 0-1: 0 crops tighter/loses FOV, "
                         "1 keeps full FOV with more black border (default: 0.0)")
    return p.parse_args()

def build_undistort_maps(K, D, dim, balance):
    """Precompute remap tables once, plus the new camera matrix used for pose estimation."""
    new_K = cv2.fisheye.estimateNewCameraMatrixForUndistortRectify(
        K, D, dim, np.eye(3), balance=balance
    )
    map1, map2 = cv2.fisheye.initUndistortRectifyMap(
        K, D, np.eye(3), new_K, dim, cv2.CV_16SC2
    )
    return map1, map2, new_K


def main():
    args = parse_args()

    undistort_enabled = not args.no_undistort
    new_K = None
    map1 = map2 = None

    if undistort_enabled:
        try:
            calib = np.load(args.calibration)
        except FileNotFoundError:
            logging.warning(f"Calibration file '{args.calibration}' not found.")
            logging.warning("Run calibrate.py first, or pass --no-undistort to skip this step.")
            return
        K, D, dim = calib["K"], calib["D"], tuple(calib["dim"])
        map1, map2, new_K = build_undistort_maps(K, D, dim, args.balance)
        logging.info(f"Loaded calibration from {args.calibration}, dim={dim}")
    else:
        logging.info("Undistortion disabled - operating on raw fisheye frames.")

    if args.marker_size is not None and not undistort_enabled:
        logging.warning("Warning: pose estimation requires undistortion. Ignoring --marker-size.")
        args.marker_size = None

    aruco_dict = cv2.aruco.getPredefinedDictionary(getattr(cv2.aruco, args.dict))

    # OpenCV >= 4.7 uses the ArucoDetector class; older versions (e.g. the
    # 4.6.x that ships in apt on Bookworm) use free functions instead.
    use_new_api = hasattr(cv2.aruco, "ArucoDetector")
    if use_new_api:
        aruco_params = cv2.aruco.DetectorParameters()
        detector = cv2.aruco.ArucoDetector(aruco_dict, aruco_params)
    else:
        logging.warning("Defaulting to old cv2 api")
        aruco_params = cv2.aruco.DetectorParameters_create()
        detector = None  # not used in the old API path

    # Object points for a single marker centered at origin, for solvePnP.
    obj_points = None
    if args.marker_size is not None:
        s = args.marker_size / 2.0
        obj_points = np.array([
            [-s,  s, 0],
            [ s,  s, 0],
            [ s, -s, 0],
            [-s, -s, 0],
        ], dtype=np.float32)

    picam2 = Picamera2()
    config = picam2.create_video_configuration(
        main={"size": (args.width, args.height), "format": "RGB888"}
    )
    picam2.configure(config)
    picam2.start()
    time.sleep(1)

    # window = "ArUco Tracking - press q to quit"
    # cv2.namedWindow(window, cv2.WINDOW_NORMAL)

    dist_coeffs_zero = np.zeros((4, 1))  # frame is already undistorted, so zero distortion for solvePnP

    prev_time = time.time()

    try:    
        while True:
            frame = picam2.capture_array()

            gray = cv2.cvtColor(frame, cv2.COLOR_RGB2GRAY)

            if undistort_enabled:
                gray = cv2.remap(gray, map1, map2, interpolation=cv2.INTER_LINEAR,
                                   borderMode=cv2.BORDER_CONSTANT)
            if use_new_api:
                corners, ids, _ = detector.detectMarkers(gray)
            else:
                # logging.warning("this is bad, it's using the old detection method and will probably crash")
                corners, ids, _ = cv2.aruco.detectMarkers(
                    gray, aruco_dict, parameters=aruco_params
                )
                
            marker_found = False
            if ids is not None:
                # cv2.aruco.drawDetectedMarkers(frame, corners, ids)

                if obj_points is not None:
                    for i, marker_id in enumerate(ids.flatten()):
                        ok, rvec, tvec = cv2.solvePnP(
                            obj_points, corners[i][0], new_K, dist_coeffs_zero
                        )
                        if ok:
                            # cv2.drawFrameAxes(frame, new_K, dist_coeffs_zero,
                            #                    rvec, tvec, args.marker_size * 0.75)
                            # x, y, z = tvec.flatten()
                            # label = f"id={marker_id} x={x:.0f} y={y:.0f} z={z:.0f}mm"
                            # corner0 = corners[i][0][0]
                            # cv2.putText(frame, label,
                            #             (int(corner0[0]), int(corner0[1]) - 10),
                            #             cv2.FONT_HERSHEY_SIMPLEX, 0.5, (0, 255, 0), 1)
                            x, y, z = [float(val) for val in tvec.flatten()]
                            data = {
                                "id": int(marker_id),
                                "x": round(x, 2),
                                "y": round(y, 2),
                                "z": round(z, 2),
                                "timestamp": time.time()
                            }
                            # logging.info(f"Marker data: {data}\n")
                            # Flush ensures the parent process reads it immediately
                            print(json.dumps(data), flush=True)
                            marker_found = True
                if not marker_found:
                    print(json.dumps({"id": None, "x": None, "y": None, "z": None, "timestamp": time.time()}), flush=True)

            now = time.time()
            fps = 1.0 / (now - prev_time) if now > prev_time else 0.0
            prev_time = now
            # cv2.putText(frame, f"FPS: {fps:.1f}", (10, 30),
                        # cv2.FONT_HERSHEY_SIMPLEX, 0.7, (0, 255, 0), 2)

            # cv2.imshow(window, frame)
            # if cv2.waitKey(1) & 0xFF == ord('q'):
            #     break
    except KeyboardInterrupt:
        pass

    finally:
        # cv2.destroyAllWindows()
        picam2.stop()


if __name__ == "__main__":
    main()