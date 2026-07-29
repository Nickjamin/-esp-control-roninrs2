"""
Converts marker 3D position (vision.py's solvePnP tvec output, in mm)
into per-joint angular speed commands for the gimbal, in degrees/sec.

x, y are already offsets from the camera's optical axis (x=0, y=0 is
dead center) - no frame-center subtraction needed, unlike a raw
pixel-coordinate approach.
"""

import config


def compute_speeds(x, y, z=None):
    """
    x, y: marker offset from the camera's optical axis, in mm.
    z: distance to marker, in mm (unused for now - reserved for
       zoom/tracking-range logic later).
    Returns dict {joint_id: speed_deg_s}.

    Positive pan speed  = move right.
    Positive tilt speed = move up.
    """
    pan_speed = _proportional(x, config.KP_PAN)
    # verify empirically whether +y in tvec is "up" or "down" for your
    # marker corner ordering - flip the sign here if tilt moves backwards
    tilt_speed = _proportional(-y, config.KP_TILT)

    return {
        config.JOINT_PAN: pan_speed,
        config.JOINT_TILT: tilt_speed,
    }


def _proportional(offset, kp):
    if abs(offset) < config.DEAD_ZONE:
        return 0.0
    speed = offset * kp
    return max(-config.MAX_SPEED_DEG_S, min(config.MAX_SPEED_DEG_S, speed))