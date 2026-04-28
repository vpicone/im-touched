"""Video-sphere sender — per-render-TOP + fragment + UDP send.

Reads each /project1/render_N TOP (one per camera in the icosahedron rig,
spec §2.2 / §11), JPEG-encodes at 4:4:4, fragments per spec §4.1, sends to
each device's discovered IP, then broadcasts a sync packet per frame.

Calibration mode (§2.6): when /project1/controls.par.Calibrate is on, we
ignore the live render and send a per-device tile (id digit, hue-coded
background, up-arrow) so you can verify which physical screen is which
during sphere assembly.

Called from /project1/sender_exec on every frame-start.
"""

import socket
import struct
import time

TILE_W, TILE_H     = 320, 240
JPEG_QUALITY       = 55
CHUNK_SIZE         = 1024
UDP_PORT           = 8888
SYNC_PORT          = 8889
TARGET_FPS         = 20
BROADCAST_IP       = '192.168.8.255'

NUM_DEVICES = 12   # icosahedron vertices, spec §11
DEVICE_TOPS = [f'render_{i}' for i in range(NUM_DEVICES)]

_sock = None
_frame_counter = 0
_last_send_time = 0.0
_calibration_cache = {}   # (device_id, num_devices) -> uint8 RGB tile
MIN_FRAME_INTERVAL = 1.0 / TARGET_FPS


def _get_sock():
    global _sock
    if _sock is None:
        _sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        _sock.setsockopt(socket.SOL_SOCKET, socket.SO_SNDBUF, 1 << 20)
        _sock.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
    return _sock


def _encode_jpeg_444(arr_u8_rgb):
    """RGB uint8 -> JPEG bytes, 4:4:4 (JPEGDEC v1.8.4 mis-decodes 4:2:0/4:2:2)."""
    import cv2
    params = [
        int(cv2.IMWRITE_JPEG_QUALITY), JPEG_QUALITY,
        int(cv2.IMWRITE_JPEG_SAMPLING_FACTOR), 0x111111,  # 4:4:4
    ]
    bgr = arr_u8_rgb[:, :, ::-1]
    ok, buf = cv2.imencode('.jpg', bgr, params)
    return buf.tobytes() if ok else None


def _make_calibration_tile(device_id, num_devices):
    """320x240 uint8 RGB: id digit, hue-coded background, up-arrow."""
    key = (device_id, num_devices)
    cached = _calibration_cache.get(key)
    if cached is not None:
        return cached
    import numpy as np
    import cv2

    # OpenCV HSV hue is 0..179 (half-degrees).  S/V chosen for vivid but not glaring.
    hue = int((device_id / max(num_devices, 1)) * 180) % 180
    hsv = np.full((TILE_H, TILE_W, 3), [hue, 200, 220], dtype=np.uint8)
    bgr = cv2.cvtColor(hsv, cv2.COLOR_HSV2BGR)

    # Up-arrow at top-center (white, with black outline by drawing slightly larger black first).
    cx = TILE_W // 2
    arrow = np.array([[cx, 18], [cx - 28, 62], [cx + 28, 62]], dtype=np.int32)
    cv2.fillPoly(bgr, [arrow], (0, 0, 0))
    arrow_inner = np.array([[cx, 24], [cx - 22, 60], [cx + 22, 60]], dtype=np.int32)
    cv2.fillPoly(bgr, [arrow_inner], (255, 255, 255))
    cv2.rectangle(bgr, (cx - 9, 60), (cx + 9, 96), (0, 0, 0), -1)
    cv2.rectangle(bgr, (cx - 6, 60), (cx + 6, 92), (255, 255, 255), -1)

    # Big device-id number, centered, white-on-black for readability over any hue.
    text = str(device_id)
    font = cv2.FONT_HERSHEY_SIMPLEX
    scale = 5.0
    thickness = 8
    (tw, th), _ = cv2.getTextSize(text, font, scale, thickness)
    tx = (TILE_W - tw) // 2
    ty = (TILE_H + th) // 2 + 15
    cv2.putText(bgr, text, (tx, ty), font, scale, (0, 0, 0),     thickness + 6, cv2.LINE_AA)
    cv2.putText(bgr, text, (tx, ty), font, scale, (255, 255, 255), thickness, cv2.LINE_AA)

    rgb = cv2.cvtColor(bgr, cv2.COLOR_BGR2RGB)
    _calibration_cache[key] = rgb
    return rgb


def _send_fragmented(jpeg_bytes, frame_id, device_id, ip):
    total = len(jpeg_bytes)
    frag_count = (total + CHUNK_SIZE - 1) // CHUNK_SIZE
    if frag_count > 32:
        debug(f'dev{device_id} tile too large: {total}B -> {frag_count} frags')
        return
    sock = _get_sock()
    for i in range(frag_count):
        chunk = jpeg_bytes[i * CHUNK_SIZE:(i + 1) * CHUNK_SIZE]
        flags = 0x01 if i == frag_count - 1 else 0x00
        hdr = struct.pack('<HBBHBB',
                          frame_id, i, frag_count - 1,
                          total, flags, device_id)
        try:
            sock.sendto(hdr + chunk, (ip, UDP_PORT))
        except OSError:
            return  # host unreachable / phantom device


def _send_sync(frame_id):
    deadline_us = int((time.monotonic() + 0.010) * 1_000_000) & 0xFFFFFFFF
    pkt = struct.pack('<BBHI', 0xAA, 0x01, frame_id & 0xFFFF, deadline_us)
    _get_sock().sendto(pkt, (BROADCAST_IP, SYNC_PORT))


def _is_calibrating():
    controls = op('controls')
    if controls is None:
        return False
    par = getattr(controls.par, 'Calibrate', None)
    return bool(par.eval()) if par is not None else False


def send_frame():
    global _frame_counter, _last_send_time
    import numpy as np

    now = time.monotonic()
    if now - _last_send_time < MIN_FRAME_INTERVAL * 0.9:
        return
    _last_send_time = now

    calibrating = _is_calibrating()
    fid = _frame_counter & 0xFFFF
    hb = mod('heartbeat')

    for device_id, top_name in enumerate(DEVICE_TOPS):
        ip = hb.get_ip(device_id)
        if ip is None:
            continue

        if calibrating:
            tile = _make_calibration_tile(device_id, NUM_DEVICES)
        else:
            top = op(top_name)
            if top is None:
                continue
            arr = top.numpyArray(delayed=True)
            if arr is None:
                continue
            arr = np.flipud(arr)
            tile = (arr[:, :, :3] * 255).astype(np.uint8)

        jpeg = _encode_jpeg_444(tile)
        if jpeg is not None:
            _send_fragmented(jpeg, fid, device_id, ip)

    _send_sync(fid)
    _frame_counter += 1
