#!/usr/bin/env python3
"""
calibrate.py

Fisheye calibration for the ZeroCam Fisheye (OV5647) on a Raspberry Pi 5.
Standalone/one-off tool - not part of the main.py runtime pipeline, run it
once (or whenever the camera/lens setup changes) to produce
fisheye_calibration.npz for vision.py.

Usage:
    python3 calibrate.py --cols 9 --rows 6 --square-size 25

Controls (in the live window):
    c       - capture the current frame (only works if a checkerboard is
              currently detected in view)
    q       - finish capturing and run calibration
    ESC     - abort without saving

Output:
    fisheye_calibration.npz containing:
        K        - camera matrix
        D        - fisheye distortion coefficients
        dim      - (width, height) of the calibration frames

To accurately capture the distortion point the camera at a grid of 9 by 6.
If the grid changes or the square size changes use arguments in the usage command.
Aim for 15-25 captures. Move the board to different positions, angles and
distances, and make sure to cover the edges/corners of the frame -
that's where fisheye distortion is most important to capture accurately.
"""

import argparse
import sys
import time

import cv2
import numpy as np
from picamera2 import Picamera2


def parse_args():
    p = argparse.ArgumentParser(description="Fisheye camera calibration")
    p.add_argument("--cols", type=int, default=9,
                    help="Number of INNER corners along the checkerboard's long side (default: 9)")
    p.add_argument("--rows", type=int, default=6,
                    help="Number of INNER corners along the checkerboard's short side (default: 6)")
    p.add_argument("--square-size", type=float, default=25.0,
                    help="Size of one checkerboard square in mm (default: 25.0). "
                         "Only affects scale, not required for undistortion, but keep it "
                         "accurate if you'll use these results for pose estimation later.")
    p.add_argument("--width", type=int, default=1280, help="Capture width")
    p.add_argument("--height", type=int, default=960, help="Capture height")
    p.add_argument("--min-captures", type=int, default=12,
                    help="Minimum captures required before calibration will run")
    p.add_argument("--output", type=str, default="fisheye_calibration.npz")
    return p.parse_args()


def main():
    args = parse_args()
    board_size = (args.cols, args.rows)

    # Object points for one checkerboard view, in the board's own coordinate
    # frame (z=0 plane). Scaled by square size so units are consistent if
    # ever reused, though calibration itself only cares about relative scale.
    objp = np.zeros((1, args.cols * args.rows, 3), np.float32)
    objp[0, :, :2] = np.mgrid[0:args.cols, 0:args.rows].T.reshape(-1, 2)
    objp *= args.square_size

    objpoints = []  # 3D points, one array per successful capture
    imgpoints = []  # 2D corner points, one array per successful capture

    picam2 = Picamera2()
    config = picam2.create_video_configuration(
        main={"size": (args.width, args.height), "format": "RGB888"}
    )
    picam2.configure(config)
    picam2.start()
    time.sleep(1)  # let auto-exposure settle

    subpix_criteria = (cv2.TERM_CRITERIA_EPS + cv2.TERM_CRITERIA_MAX_ITER, 30, 0.1)

    print(f"Looking for a {args.cols}x{args.rows} inner-corner checkerboard.")
    print("Press 'c' to capture when corners are detected (highlighted), 'q' to finish, ESC to abort.\n")

    window = "Calibration - press c to capture, q to finish"
    cv2.namedWindow(window, cv2.WINDOW_NORMAL)

    try:
        while True:
            frame = picam2.capture_array()
            gray = cv2.cvtColor(frame, cv2.COLOR_RGB2GRAY)

            found, corners = cv2.findChessboardCorners(
                gray, board_size,
                cv2.CALIB_CB_ADAPTIVE_THRESH + cv2.CALIB_CB_FAST_CHECK + cv2.CALIB_CB_NORMALIZE_IMAGE
            )

            display = frame.copy()
            if found:
                corners_refined = cv2.cornerSubPix(
                    gray, corners, (3, 3), (-1, -1), subpix_criteria
                )
                cv2.drawChessboardCorners(display, board_size, corners_refined, found)
            else:
                corners_refined = None

            cv2.putText(display, f"Captures: {len(objpoints)}/{args.min_captures}+",
                        (10, 30), cv2.FONT_HERSHEY_SIMPLEX, 0.8,
                        (0, 255, 0) if found else (0, 0, 255), 2)

            cv2.imshow(window, display)
            key = cv2.waitKey(1) & 0xFF

            if key == ord('c') and found:
                objpoints.append(objp)
                imgpoints.append(corners_refined)
                print(f"Captured view {len(objpoints)}")
            elif key == ord('q'):
                break
            elif key == 27:  # ESC
                print("Aborted, nothing saved.")
                sys.exit(0)
    finally:
        cv2.destroyAllWindows()
        picam2.stop()

    if len(objpoints) < args.min_captures:
        print(f"Only {len(objpoints)} captures - need at least {args.min_captures}. Aborting.")
        sys.exit(1)

    print(f"\nRunning fisheye calibration on {len(objpoints)} views...")

    dim = gray.shape[::-1]  # (width, height)
    K = np.zeros((3, 3))
    D = np.zeros((4, 1))
    rvecs = [np.zeros((1, 1, 3), dtype=np.float64) for _ in range(len(objpoints))]
    tvecs = [np.zeros((1, 1, 3), dtype=np.float64) for _ in range(len(objpoints))]

    calib_flags = (
        cv2.fisheye.CALIB_RECOMPUTE_EXTRINSIC
        + cv2.fisheye.CALIB_CHECK_COND
        + cv2.fisheye.CALIB_FIX_SKEW
    )

    try:
        rms, K, D, rvecs, tvecs = cv2.fisheye.calibrate(
            objpoints, imgpoints, dim, K, D, rvecs, tvecs, calib_flags,
            (cv2.TERM_CRITERIA_EPS + cv2.TERM_CRITERIA_MAX_ITER, 30, 1e-6)
        )
    except cv2.error as e:
        print("Calibration failed - this usually means one or more captures is an outlier.")
        print("Try recapturing with more varied angles/positions, especially near the frame edges.")
        print(f"OpenCV error: {e}")
        sys.exit(1)

    print(f"Done. RMS reprojection error: {rms:.4f} (lower is better, <1.0 is generally good)")

    np.savez(args.output, K=K, D=D, dim=dim)
    print(f"Saved calibration to {args.output}")


if __name__ == "__main__":
    main()
