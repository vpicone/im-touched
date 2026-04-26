"""UDP sender. Spec §3 / §4.

Paste into a Text DAT named `sender`. `onCook` runs per frame of whatever
Execute DAT drives it; `source_null` is the atlas TOP.
"""

import socket
import struct
import time

# TODO(spec §3): import cv2, numpy only when needed; add fallback if cv2 missing.

TILE_W, TILE_H = 320, 240   # landscape
ATLAS_COLS     = 5
JPEG_QUALITY   = 55      # <=60 to keep frames <=32 KB (§4.1 32-fragment cap)
# Must encode at 4:4:4 — JPEGDEC v1.8.4 on the ESP32-S3 mis-decodes chroma-
# subsampled JPEGs. For cv2.imencode, use IMWRITE_JPEG_SAMPLING_FACTOR = 4:4:4.
JPEG_SUBSAMPLING = 0  # 4:4:4 for Pillow; for cv2 use the sampling-factor flag
CHUNK_SIZE     = 1024
UDP_PORT       = 8888
SYNC_PORT      = 8889
BROADCAST_IP   = "192.168.4.255"
TARGET_FPS     = 20
NUM_DEVICES    = 12   # icosahedron vertices (spec §2.2 / §11)

CALIBRATION_MODE = False  # §2.6

devices = [
    (f"192.168.4.{101 + i}",
     (i % ATLAS_COLS) * TILE_W,
     (i // ATLAS_COLS) * TILE_H)
    for i in range(NUM_DEVICES)
]

sock = None  # created lazily in onCook; see TODO

frame_counter = 0
last_send_time = 0.0
MIN_FRAME_INTERVAL = 1.0 / TARGET_FPS


def onCook(frame):
    # TODO(spec §3):
    #   - Rate-limit using monotonic clock (handle drift + idle jump).
    #   - arr = op('source_null').numpyArray(delayed=True)
    #   - np.flipud(arr); uint8; BGR; cv2.imencode per tile.
    #   - _send_fragmented for each device, then broadcast sync 3x @ 2ms.
    #   - In CALIBRATION_MODE: call calibration.render_tile(device_id) instead.
    return


def _send_fragmented(jpeg_bytes, frame_id, device_id, ip):
    # TODO(spec §4.1):
    #   - frag_count = ceil(len/CHUNK_SIZE); drop if > 32.
    #   - struct.pack('<HBBHBB', frame_id, i, frag_count-1, total, flags, device_id)
    return
