#!/usr/bin/env python3
"""RSSI survey for sphere assembly. Spec §6.3.

Walk around the sphere; listens to device heartbeats and logs RSSI per
device_id. Flag any position below -75 dBm; consider adding a second AP.

Depends on the firmware heartbeat including RSSI (extend HeartbeatPacket
or send a separate diagnostic packet). See spec §4.3.
"""

import socket
import struct
import time

HB_PORT = 8890

# TODO(spec §6.3):
#   - Extend HeartbeatPacket with int8 rssi (firmware side).
#   - Here: bind UDP 8890, print rolling min/avg/max per device_id.
#   - CSV output for post-assembly review.


def main():
    # TODO
    print("rssi_survey: not implemented")


if __name__ == '__main__':
    main()
