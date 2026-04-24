"""Calibration-mode tile generator. Spec §2.6.

Builds a 240x320 tile per device showing:
  - device_id as a large digit
  - HSV hue = device_id / N * 360 as background
  - an up-arrow to verify physical rotation == virtual up-vector

Used by sender.py when CALIBRATION_MODE = True.
"""


def render_tile(device_id, num_devices):
    """Return a (320, 240, 3) uint8 RGB array ready for JPEG encode."""
    # TODO(spec §2.6):
    #   - np.zeros((320, 240, 3), dtype=np.uint8)
    #   - fill with HSV->RGB(device_id / num_devices, 0.9, 0.9)
    #   - cv2.putText(img, str(device_id), ...) large, centered
    #   - draw up-arrow polyline near top
    return None
