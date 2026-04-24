# Physical calibration

Spec §2.6. There is no canonical "top-left" on a sphere, so device IDs get
confused during assembly. Calibration mode exists to catch that.

## Procedure

1. Set `CALIBRATION_MODE = True` in [../touchdesigner/python/sender.py](../touchdesigner/python/sender.py).
2. Power on the sphere.
3. Walk around. For each screen verify:
   - **ID digit** matches the expected device_index for that physical position.
   - **Hue** matches the expected one (HSV hue = `device_id / N * 360`).
   - **Up-arrow** points to the viewer's notion of "up" (sphere equator: world-Y;
     poles: see spec §2.3 degenerate case).
4. Mismatches: either (a) swap the physical module, (b) re-provision its NVS
   `device_index`, or (c) change its `screen_rotation` (0..3).

## Budget

Budget a full session. Allow extra time if using Pattern A binaries
(re-flashing is slower than re-provisioning).
