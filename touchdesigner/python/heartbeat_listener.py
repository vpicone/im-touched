"""Heartbeat listener. Spec §4.3.

Listens on UDP port 8890 for HeartbeatPacket. Updates a Table DAT with one
row per device; flag any device silent > 3 s.

Paste into a Text DAT named `heartbeat_listener`; run as a startup Execute DAT.
"""

import socket
import struct

HB_PORT = 8890
HB_MAGIC = 0xBB
HB_STRUCT = '<BBHIIHH'   # magic, dev_id, last_frame_id, uptime, free_heap, cf, df

# TODO(spec §4.3):
#   - Non-blocking socket on 0.0.0.0:8890.
#   - On each packet: validate magic, unpack, update op('hb_table') row device_id.
#   - Track last-heard timestamp; flag rows with age > 3.0 s as offline.


def onStart():
    # TODO: create socket, attach to Execute DAT frameStart callback.
    return


def onFrameStart(frame):
    # TODO: drain socket non-blocking.
    return
