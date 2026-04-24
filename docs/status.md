# Project status and roadmap

Last updated: 2026-04-24 — after successful 5-device DHCP swarm bring-up.

## What's working end-to-end

Full wire-protocol pipeline validated on 5 physical ES3C28P modules:

| Stage                          | Impl                                           | Spec |
|--------------------------------|------------------------------------------------|------|
| TD 6-camera octahedron rig     | `/project1/cam_0..5` + `render_0..5`            | §2.2, §2.3, §11 |
| JPEG 4:4:4 encode + fragment   | `touchdesigner/python/sender.py`                | §3, §4.1 |
| Sync broadcast                 | single-packet / frame, 8889                     | §4.2 |
| Heartbeat listener             | `/project1/heartbeat` + `hb_table`              | §4.3 |
| Auto device_id → IP discovery  | heartbeat src_ip captured, fed to sender        | (beyond spec; replaces static IP during bring-up) |
| NVS-backed device config       | `nvs_config` + `prov` console task              | §5.9 Pattern B |
| 4-slot PSRAM reassembly ring   | `frame_buffer.cpp`                              | §5.3 |
| JPEGDEC → 150 KB internal RGB565 back buffer → DMA | `jpeg_decode.cpp` + `display_driver.cpp` | §5.2, §5.4 |
| Sync-aware present             | `sync.cpp` (wait only when sync is behind)      | §5.6 |
| WiFi STA, no power save        | `wifi_setup.cpp`                                | §5.7 |

Sustained throughput: ~15 fps/device at 60 MHz SPI (see [memory note](../.claude/projects/-Users-hume-Projects-video-sphere/memory/project_spi_60mhz_ceiling.md)).
Encoder must use subsampling=0 ([memory note](../.claude/projects/-Users-hume-Projects-video-sphere/memory/project_jpegdec_needs_444.md)).

## What's left for a real sphere

Ordered by when it becomes blocking.

### Hardware / assembly (blocks §7 step 5)

- 6th board — when it arrives, flash with `device_index=5` via `tools/provision_device.py`
- Physical sphere frame + mounting
- Power distribution (spec §6.3): aggregate 5-6 A at 5 V; central hub vs. distributed bus TBD
- Cable routing (spec §6.3: single south-pole aggregation point recommended)

### Commissioning (§7 step 4 → step 5)

- **Physical calibration session** (spec §2.6):
  - Build a calibration-mode path in the sender that renders per-device ID + hue + up-arrow instead of the live atlas.  See the scaffolded `touchdesigner/python/calibration.py`.
  - Walk around the assembled sphere, verify each screen's digit / hue / up-arrow match its mounted position.
  - If a screen's mounting is rotated 90°/180°/270°, fix via `tools/provision_device.py --rotation N`.
  - Non-90° rolls have to be fixed on the TD side by rotating that camera's up-vector (firmware can't do it without full re-render).
- **AP survey** (spec §6.3): confirm every mounted screen gets > -75 dBm. `tools/rssi_survey.py` is scaffolded but needs firmware-side RSSI in the heartbeat packet to light up.

### Network transition (DHCP → dedicated sphere AP)

Right now every device is on the existing `touch-me` DHCP network and TD learns IPs from heartbeats. For production:

- Stand up the dedicated 2.4 GHz router per §6.1 (fixed channel 1/6/11, HT20, 802.11n only, DTIM=1, no internet uplink).
- Rebuild firmware with `-DWIFI_USE_STATIC_IP` — devices will claim `192.168.4.(100 + device_index)` and the IP-discovery-via-heartbeat path becomes redundant but harmless.
- Point TD's `BROADCAST_IP` in `sender.py` at `192.168.4.255`.

### Perf / robustness follow-ups

None of these block the 6-screen demo; all are optimizations.

- **Double internal back buffer** for decode-while-DMA overlap: currently decode (30 ms) and DMA (30 ms) run serially → 15 fps ceiling.  Two 150 KB buffers in internal SRAM (300 KB of 330 KB available — tight but fits) lets the next decode start while DMA pushes the previous frame → ~30 fps ceiling.
- **80 MHz SPI** — only reachable with a board revision with shorter traces; this module tears at 80.
- **Sync redundancy**: sender currently emits one sync packet per frame (removed the 3× with 2 ms spacing because `time.sleep()` in TD blocks the main thread).  If multi-device desync ever appears, re-add via `run(delayFrames=1/2)`.
- **RSSI in heartbeat** + `tools/rssi_survey.py` finalization.
- **Adaptive quality**: spec §6.2 suggests dropping to q=50 or 15 fps at N≥13.  Hook based on aggregate `df/s` from the heartbeat table.
- **Layout TOP atlas in TD** — never got it laying out 6 tiles correctly; sender currently reads each `render_N` TOP directly.  Cost is identical, but single-call atlas would be cleaner.  Possibly fix with a hand-built Composite TOP + per-input Transform TOP pipeline instead of Layout TOP.

### Per-device tuning knobs that exist but haven't been exercised

- `screen_rotation` (0..3) — per-device NVS value.  Not yet needed because all 5 boards are mounted the same.
- `WIFI_USE_STATIC_IP` build flag — flip when dedicated AP comes up.

## File map (as of this writing)

```
firmware/
  platformio.ini          pure espidf, pioarduino platform
  CMakeLists.txt          trivial project wrapper
  sdkconfig.defaults      PSRAM OPI 80M, Wi-Fi RX buffers, USB-Serial-JTAG console
  src/
    main.cpp              boot, NVS init, task kickoff
    config.h              wire constants + pulls secrets.h
    nvs_config.{h,cpp}    NVS namespace "vs", keys "dev_idx" "rot"
    provisioning.{h,cpp}  stdin parser: 'prov N R' / 'get'
    display/
      lgfx_config.h       ILI9341 pin map + 60 MHz SPI
      display_driver.*    back buffer alloc, DMA present, test pattern
      jpeg_decode.*       decode task, sync-aware present
    frame/
      frame_buffer.*      4-slot PSRAM reassembly ring
      sync.*              sync packet listener + task notify
    net/
      protocol.h          packet struct definitions (§4)
      wifi_setup.*        STA, DHCP by default, WIFI_USE_STATIC_IP flag
      udp_receive.*       port 8888 reassembly, drops->heartbeat counter
      heartbeat.*         1 Hz broadcast on 8890
  lib/JPEGDEC/            vendored (Arduino-only registry metadata blocked LDF)
touchdesigner/
  python/
    sender.py             per-render-TOP read, 4:4:4 encode, IP-by-heartbeat routing
    heartbeat_listener.py original scaffold (live copy lives in /project1/heartbeat)
    ...
tools/
  provision_device.py     serial command driver for the 'prov' / 'get' commands
  send_jpeg.py            standalone single-frame test sender
docs/
  bringup.md              §7 step checklist
  calibration.md          §2.6 procedure (still pointing at un-implemented TD calibration path)
  network.md              addressing + AP config
  status.md               (this file)
```
