# video-sphere

Wireless video wall driven by TouchDesigner → ESP32-S3 / ILI9341, arranged as a
spherical inward-facing display. See [video_sphere_spec.md](video_sphere_spec.md)
for the full spec.

## Layout

    firmware/         PlatformIO project (ESP32-S3, pure ESP-IDF)
    touchdesigner/    Python sources for Text DATs (geometry, sender, calibration)
    tools/            Standalone helpers (NVS provisioning, RSSI survey)
    hardware/         OpenSCAD source + STLs for the printable hub, stems, base
    docs/             Bring-up, calibration, network runbooks; current status

## Bring-up

Follow the order in [docs/bringup.md](docs/bringup.md) (mirrors spec §7). Do not
skip steps: one screen → two → four → 6-screen octahedron rig → full N.

For current state and what's left, see [docs/status.md](docs/status.md).
