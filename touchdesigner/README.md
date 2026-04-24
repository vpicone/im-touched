# TouchDesigner side

Paste each `python/*.py` file into a Text DAT with the matching name.

| File                    | Text DAT name       | Spec §   | Notes |
|-------------------------|---------------------|----------|-------|
| `geometry.py`           | `geometry`          | 2.2, 2.3 | Camera-position generators |
| `setup_cameras.py`      | `setup_cameras`     | 2.5      | Replicator callback; builds N Camera COMPs |
| `sender.py`             | `sender`            | 3        | onCook: atlas -> tile -> JPEG -> UDP |
| `calibration.py`        | `calibration`       | 2.6      | Calibration-mode tile generator (ID, hue, arrow) |
| `heartbeat_listener.py` | `heartbeat_listener`| 4.3      | Listens on 8890, surfaces per-device status |

## Network parameters

Keep in sync with [../firmware/src/config.h](../firmware/src/config.h):

    UDP_PORT      = 8888
    SYNC_PORT     = 8889
    HEARTBEAT     = 8890
    BROADCAST_IP  = 192.168.4.255
    DEVICE_BASE   = 192.168.4.101

## Atlas

Single Null TOP named `source_null` referencing the atlas composite. 240x320
tiles, 5 wide (§3).
