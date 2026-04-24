#!/usr/bin/env python3
"""Fragment a JPEG file and send to a device per spec §4.1.

Standalone test harness: skips TouchDesigner, proves the UDP -> reassembly ->
JPEGDEC -> display path on its own.

Usage:
    python tools/send_jpeg.py --host 192.168.8.183 path/to/tile.jpg
    python tools/send_jpeg.py --host 192.168.8.183 --device-id 0 --gen 320x240
"""

import argparse
import io
import socket
import struct
import sys
import time

CHUNK = 1024
PORT = 8888


def make_test_jpeg(size_str, quality=55):
    w, h = (int(v) for v in size_str.lower().split("x"))
    try:
        from PIL import Image, ImageDraw
    except ImportError:
        sys.exit("--gen requires Pillow: pip install pillow")
    img = Image.new("RGB", (w, h), (0, 0, 0))
    d = ImageDraw.Draw(img)
    bands = [(255, 255, 255), (255, 0, 0), (0, 255, 0), (0, 0, 255),
             (255, 255, 0), (0, 255, 255), (255, 0, 255), (128, 128, 128)]
    bh = h // len(bands)
    for i, c in enumerate(bands):
        d.rectangle([0, i * bh, w, (i + 1) * bh], fill=c)
    d.text((w // 2 - 30, h // 2 - 8), "TEST", fill=(0, 0, 0))
    buf = io.BytesIO()
    # subsampling=0 (4:4:4) is required: JPEGDEC v1.8.4 on the S3 mis-decodes
    # 4:2:0/4:2:2 JPEGs. See memory/project_jpegdec_needs_444.md.
    img.save(buf, format="JPEG", quality=quality, subsampling=0)
    return buf.getvalue()


def send(host, data, device_id, frame_id):
    size = len(data)
    frag_count = (size + CHUNK - 1) // CHUNK
    if frag_count > 32:
        sys.exit(f"too many fragments ({frag_count} > 32); drop JPEG quality")

    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    for i in range(frag_count):
        chunk = data[i * CHUNK:(i + 1) * CHUNK]
        flags = 0x01 if i == frag_count - 1 else 0x00
        hdr = struct.pack('<HBBHBB',
                          frame_id & 0xFFFF, i, frag_count - 1,
                          size, flags, device_id)
        sock.sendto(hdr + chunk, (host, PORT))
        # Tiny gap — avoid blasting all fragments faster than the S3 can drain.
        time.sleep(0.0005)
    sock.close()
    print(f"sent {size} B in {frag_count} fragments to {host}:{PORT} "
          f"(device_id={device_id}, frame_id={frame_id})")


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--host", required=True)
    p.add_argument("--device-id", type=int, default=0)
    p.add_argument("--frame-id", type=int, default=1)
    p.add_argument("--gen", help="Generate a test JPEG (e.g. 320x240)")
    p.add_argument("--quality", type=int, default=55)
    p.add_argument("jpeg", nargs="?", help="Path to JPEG file (or use --gen)")
    args = p.parse_args()

    if args.gen:
        data = make_test_jpeg(args.gen, args.quality)
    elif args.jpeg:
        with open(args.jpeg, "rb") as f:
            data = f.read()
    else:
        p.error("provide a JPEG path or --gen WxH")

    send(args.host, data, args.device_id, args.frame_id)


if __name__ == "__main__":
    main()
