#!/usr/bin/env python3
"""Provision DEVICE_INDEX + SCREEN_ROTATION into NVS. Spec §5.9 Pattern B.

Talks to the firmware's provisioning task over USB-Serial-JTAG.

Usage:
    python tools/provision_device.py --port /dev/cu.usbmodem1301 \
        --device-index 3 --rotation 1

    python tools/provision_device.py --port /dev/cu.usbmodem1301 --get
"""

import argparse
import sys
import time

try:
    import serial  # pyserial
except ImportError:
    sys.exit('pyserial required: ~/.platformio/penv/bin/pip install pyserial')


def send_line(port, line, expect_prefix='OK', timeout=3.0):
    with serial.Serial(port, 115200, timeout=0.3) as s:
        # Drain any pending log output so our response isn't mixed in.
        s.reset_input_buffer()
        s.write((line + '\n').encode())
        s.flush()
        deadline = time.time() + timeout
        buf = b''
        while time.time() < deadline:
            chunk = s.read(256)
            if chunk:
                buf += chunk
                for ln in buf.splitlines(True):
                    if ln.endswith(b'\n'):
                        text = ln.decode('utf-8', errors='replace').strip()
                        if text.startswith('ERR:') or text.startswith('OK:'):
                            print(text)
                            return text.startswith(expect_prefix)
        print('timed out; no OK/ERR response')
        return False


def main():
    p = argparse.ArgumentParser()
    p.add_argument('--port', required=True)
    p.add_argument('--device-index', type=int)
    p.add_argument('--rotation', type=int, choices=[0, 1, 2, 3], default=1)
    p.add_argument('--get', action='store_true', help='Query current config')
    args = p.parse_args()

    if args.get:
        ok = send_line(args.port, 'get')
    elif args.device_index is None:
        p.error('provide --device-index N, or --get')
    else:
        ok = send_line(args.port,
                       f'prov {args.device_index} {args.rotation}',
                       timeout=5.0)
    sys.exit(0 if ok else 1)


if __name__ == '__main__':
    main()
