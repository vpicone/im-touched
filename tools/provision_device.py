#!/usr/bin/env python3
"""Provision DEVICE_INDEX + SCREEN_ROTATION into NVS. Spec §5.9 Pattern B.

Usage:
    python tools/provision_device.py --port /dev/tty.usbmodem1101 \\
        --device-index 3 --rotation 0

Strategy (pick one during implementation):
  A. Firmware exposes a serial-command mode at boot; this script writes
     "SET idx=3 rot=0" over serial.
  B. Use espefuse/esptool's nvs_partition_gen.py to flash a pre-baked
     NVS image per device.

Option A keeps binaries identical across the fleet and is recommended.
"""

import argparse


def main():
    p = argparse.ArgumentParser()
    p.add_argument('--port', required=True)
    p.add_argument('--device-index', type=int, required=True)
    p.add_argument('--rotation', type=int, default=0, choices=[0, 1, 2, 3])
    args = p.parse_args()

    # TODO(spec §5.9): talk to firmware provisioning shell over serial.
    print(f"would provision {args.port}: idx={args.device_index} rot={args.rotation}")


if __name__ == '__main__':
    main()
