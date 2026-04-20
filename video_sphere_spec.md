# Wireless Video Wall Spec: TouchDesigner → ESP32-S3 (Spherical Inward-Facing Display)

**Target:** AI coding assistant (Claude Code) implementing both the TouchDesigner-side Python and the ESP32-S3 PlatformIO firmware.

**Scope:** 10–20 ESP32-S3 modules (ES3C28P / ES3N28P with 2.8" ILI9341 IPS), arranged on a sphere with screens facing inward toward a common center. Each screen is driven by its own virtual camera in TouchDesigner, positioned at the matching point on a virtual sphere and aimed at the virtual object at center. Viewer walks around the outside; the rendered object appears to float inside the sphere with correct multi-angle perspective. Streaming over WiFi UDP at 15–25 fps.

This document supersedes prior versions.

---

## 1. Architectural Overview

### 1.1 The display concept

The physical sphere is a discrete light-field display. Each screen shows what a camera at that sphere position would see looking toward the center. As a viewer walks around the outside, they see the correct perspective of the virtual object from whichever direction they're facing — the same way a holographic display works, but implemented as a finite set of viewpoints rather than a continuous light field.

Because N is small (10–20 screens for a sphere), the viewer will primarily perceive the illusion when looking roughly head-on at a screen. Oblique views between screens show partial perspective; this is inherent to a discrete light-field display and acceptable for this application.

### 1.2 Core pipeline

```
[N virtual cameras on a virtual sphere, all looking inward at origin]
        ↓ (all render into one atlas TOP)
[Atlas TOP: e.g. 1200×1280 for 5×4 grid of 240×320 tiles]
        ↓ single numpyArray(delayed=True) call per frame
[Python: slice atlas into tiles, JPEG-encode each, fragment, send UDP]
        ↓ WiFi (2.4 GHz, dedicated AP)
[N ESP32-S3 modules, each with static IP]
        ↓ reassemble → JPEGDEC → DMA → ILI9341
[N physical screens on a sphere, each at the matching physical position]
```

Crucially, the downstream pipeline (atlas slicing, UDP, firmware) does not care about 3D geometry. All the spherical-layout complexity lives in TouchDesigner camera setup; everything after the atlas TOP is identical to a flat-grid configuration.

### 1.3 Physical-to-virtual correspondence (CRITICAL)

For each screen index `i`:
- Physical screen `i` sits at 3D position `P_i` on the physical sphere, with its normal pointing toward the sphere's center.
- Virtual camera `i` sits at the matching 3D position `P_i` (scaled to virtual units) on the virtual sphere, aimed at the virtual origin.
- Each screen also has a physical *rotation about its normal axis* (which way is "up" on the screen). The virtual camera's up-vector and/or the ESP32's display rotation setting must match this.

Any mismatch in position, aim, or roll produces visible perspective errors — the object appears to "slide" as the viewer walks past. The calibration procedure in §2.6 exists to get this right.

---

## 2. TouchDesigner Setup

### 2.1 Goal

Produce a single atlas TOP containing N tiles of 240×320, where tile `i` is the rendered view from virtual camera `i`. Camera positions form an even distribution on a sphere. All cameras point at a shared target at the origin.

### 2.2 Distribution math

For **N = 12**, use **icosahedron vertices** — mathematically optimal even distribution.
For **N = 20**, use **dodecahedron vertices** — same.
For any other N (10, 14, 16, 18, etc.), use the **Fibonacci sphere** algorithm — near-optimal and works for arbitrary N.

Drop this Python into a Text DAT in TouchDesigner (e.g., `geometry`):

```python
import math

def fibonacci_sphere(n, radius=1.0):
    """Near-even distribution of n points on a sphere. Returns list of (x,y,z)."""
    pts = []
    phi = math.pi * (3.0 - math.sqrt(5.0))  # golden angle
    for i in range(n):
        y = 1.0 - (i / max(n - 1, 1)) * 2.0   # 1 → -1
        r_xy = math.sqrt(max(0.0, 1.0 - y*y))
        theta = phi * i
        x = math.cos(theta) * r_xy
        z = math.sin(theta) * r_xy
        pts.append((x * radius, y * radius, z * radius))
    return pts

def icosahedron_vertices(radius=1.0):
    """12 vertices of a regular icosahedron, on a sphere of given radius."""
    phi = (1.0 + math.sqrt(5.0)) / 2.0
    raw = [
        (-1,  phi,  0), ( 1,  phi,  0), (-1, -phi,  0), ( 1, -phi,  0),
        ( 0, -1,   phi),( 0,  1,   phi),( 0, -1,  -phi),( 0,  1,  -phi),
        ( phi, 0,  -1), ( phi, 0,   1), (-phi, 0,  -1), (-phi, 0,   1),
    ]
    scale = radius / math.sqrt(1.0 + phi*phi)
    return [(x*scale, y*scale, z*scale) for x, y, z in raw]

def dodecahedron_vertices(radius=1.0):
    """20 vertices of a regular dodecahedron, on a sphere of given radius."""
    phi = (1.0 + math.sqrt(5.0)) / 2.0
    inv = 1.0 / phi
    raw = []
    for sx in (-1, 1):
        for sy in (-1, 1):
            for sz in (-1, 1):
                raw.append((sx, sy, sz))  # 8 cube corners
    for sy in (-1, 1):
        for sz in (-1, 1):
            raw.append((0.0, sy*inv, sz*phi))
    for sx in (-1, 1):
        for sy in (-1, 1):
            raw.append((sx*inv, sy*phi, 0.0))
    for sx in (-1, 1):
        for sz in (-1, 1):
            raw.append((sx*phi, 0.0, sz*inv))
    scale = radius / math.sqrt(3.0)
    return [(x*scale, y*scale, z*scale) for x, y, z in raw]


def get_camera_positions(n, radius=1.0):
    """Returns list of (x,y,z) positions for n evenly-ish spaced cameras."""
    if n == 12:
        return icosahedron_vertices(radius)
    if n == 20:
        return dodecahedron_vertices(radius)
    return fibonacci_sphere(n, radius)
```

### 2.3 Camera orientation ("up" vector convention)

Each camera must (a) point at the origin, and (b) have a chosen "up" direction so the rendered image is oriented the way the physical screen expects. The convention below keeps every screen "right-side up" relative to a viewer walking around the sphere equator, and handles poles gracefully.

Convention:
- **Forward:** `-P_i` (aim at origin).
- **Up reference:** world-Y `(0, 1, 0)`.
- **Right:** `normalize(cross(forward, up_ref))`.
- **Up:** `normalize(cross(right, forward))`.
- **Degenerate case:** if `P_i` is nearly parallel to world-Y (top/bottom poles), switch `up_ref` to world-Z `(0, 0, 1)`.

```python
def camera_basis(position):
    """Given camera position on sphere, return (forward, right, up) unit vectors."""
    import math
    px, py, pz = position
    mag = math.sqrt(px*px + py*py + pz*pz) or 1.0
    fx, fy, fz = -px/mag, -py/mag, -pz/mag
    if abs(fy) > 0.95:
        ux_ref, uy_ref, uz_ref = 0.0, 0.0, 1.0
    else:
        ux_ref, uy_ref, uz_ref = 0.0, 1.0, 0.0
    rx = fy*uz_ref - fz*uy_ref
    ry = fz*ux_ref - fx*uz_ref
    rz = fx*uy_ref - fy*ux_ref
    rm = math.sqrt(rx*rx + ry*ry + rz*rz) or 1.0
    rx, ry, rz = rx/rm, ry/rm, rz/rm
    ux = ry*fz - rz*fy
    uy = rz*fx - rx*fz
    uz = rx*fy - ry*fx
    return (fx, fy, fz), (rx, ry, rz), (ux, uy, uz)
```

In TouchDesigner, the simplest way to apply this is:
1. Set each Camera COMP's `tx/ty/tz` to `P_i`.
2. Set its Look At parameter to a Null COMP at the origin.
3. Set "Look At Up Vector" to world-Y (handle polar cameras by rotating their roll manually, or branch to world-Z reference).

Alternatively, compute the full rotation yourself and set `rx/ry/rz` explicitly — necessary if TD's Look At convention doesn't match what you want at the poles.

### 2.4 FOV selection

Each camera's FOV determines how much of the virtual interior the screen shows. The object at origin should comfortably fill most of the frame without clipping. Heuristic:

```
fov_horizontal = 2 * atan((object_radius / fill_factor) / sphere_radius)
```

where `object_radius` is the virtual object's bounding-sphere radius, `sphere_radius` is the camera sphere's radius, and `fill_factor` is how much of the screen the object should fill (0.6–0.8 works well; 0.7 as default).

Example: `object_radius = 0.3`, `sphere_radius = 0.5`, `fill_factor = 0.7` → FOV ≈ 81° horizontal. Wide; if the object looks too "pushed forward," reduce fill factor to 0.5–0.6 (narrower FOV, object appears deeper inside the sphere).

For portrait-oriented 240×320 ILI9341, compute vertical FOV: `fov_vertical = 2 * atan(tan(fov_horizontal/2) * (320/240))`. TD's Camera COMP usually takes one FOV; specify which axis aligns with your mounting.

### 2.5 Building the camera rig

Two viable approaches:

**Approach A: scripted (recommended for N > 12).** A Text DAT (`setup_cameras`) creates N Camera COMPs programmatically with correct transforms. Re-runnable when N changes. Use a Replicator COMP with a template Camera COMP and a callback that writes `tx/ty/tz` and Look At target per copy.

**Approach B: SOP-driven (good for inspection).** Create an Icosahedron or Sphere SOP with N points, convert to CHOP via SOP to CHOP, drive N Camera COMP transforms from the channels. You can visualize camera positions directly on the SOP.

Downstream (identical either way):
- Each Camera COMP → a Render Select TOP at 240×320 (or use TD 2023.11+ multi-camera Render TOP).
- Combine all N via Composite TOP or Layout TOP in a grid: `ATLAS_COLS` across, `ceil(N/ATLAS_COLS)` down.
- Name the final atlas TOP `atlas_out`; create a Null TOP `source_null` referencing it.

### 2.6 Calibration mode (ESSENTIAL for spherical layouts)

With a spherical arrangement there is no canonical "top-left" origin, so confusing device IDs during assembly is extremely easy. Build a calibration mode into the sender:

- Toggle `CALIBRATION_MODE = True`.
- Instead of reading `atlas_out`, generate a tile per device showing:
  - The `device_id` as a large digit
  - A solid background color unique to that device (HSV hue = `device_id / N * 360`)
  - An arrow pointing "up" (to verify physical rotation matches virtual up-vector)
- Power on the sphere; walk around, verify every screen shows the expected ID, color, and up-arrow.
- Fix any mismatch by swapping physical position, reassigning IP, or adjusting that device's `SCREEN_ROTATION`.

You will need this during initial assembly. Budget a full session for calibration.

### 2.7 Vertical flip (still critical)

`numpyArray()` returns image data with origin at bottom-left (OpenGL). Apply `np.flipud()` on the CPU after converting to uint8. Prefer this central fix over per-device LovyanGFX rotation — it keeps calibration predictable.

---

## 3. Python Sender (TouchDesigner)

Unchanged from the flat-grid version — the atlas doesn't care how it was produced.

```python
import socket
import struct
import cv2
import numpy as np
import time

TILE_W, TILE_H   = 240, 320
ATLAS_COLS       = 5
JPEG_QUALITY     = 55
CHUNK_SIZE       = 1024
UDP_PORT         = 8888
SYNC_PORT        = 8889
BROADCAST_IP     = "192.168.4.255"
TARGET_FPS       = 20

NUM_DEVICES = 20
devices = [
    (f"192.168.4.{101+i}",
     (i % ATLAS_COLS) * TILE_W,
     (i // ATLAS_COLS) * TILE_H)
    for i in range(NUM_DEVICES)
]

sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
sock.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
sock.setsockopt(socket.SOL_SOCKET, socket.SO_SNDBUF, 1 << 20)

frame_counter = 0
last_send_time = 0.0
MIN_FRAME_INTERVAL = 1.0 / TARGET_FPS

def onCook(frame):
    global frame_counter, last_send_time

    now = time.monotonic()
    if now - last_send_time < MIN_FRAME_INTERVAL * 0.9:
        return
    if now - last_send_time > MIN_FRAME_INTERVAL * 2.5:
        last_send_time = now
    else:
        last_send_time += MIN_FRAME_INTERVAL

    arr = op('source_null').numpyArray(delayed=True)
    if arr is None:
        return

    arr = np.flipud(arr)                              # OpenGL → screen origin
    img = (arr[:, :, :3] * 255).astype(np.uint8)
    encode_param = [int(cv2.IMWRITE_JPEG_QUALITY), JPEG_QUALITY]
    frame_id = frame_counter & 0xFFFF

    for device_id, (ip, cx, cy) in enumerate(devices):
        tile = img[cy:cy+TILE_H, cx:cx+TILE_W]
        tile_bgr = tile[:, :, ::-1]
        ok, buf = cv2.imencode('.jpg', tile_bgr, encode_param)
        if not ok:
            continue
        _send_fragmented(buf.tobytes(), frame_id, device_id, ip)

    display_deadline_us = int((time.monotonic() + 0.010) * 1_000_000) & 0xFFFFFFFF
    sync = struct.pack('<BBHI', 0xAA, 0x01, frame_id, display_deadline_us)
    for i in range(3):
        sock.sendto(sync, (BROADCAST_IP, SYNC_PORT))
        if i < 2:
            time.sleep(0.002)

    frame_counter += 1


def _send_fragmented(jpeg_bytes, frame_id, device_id, ip):
    total_size = len(jpeg_bytes)
    frag_count = (total_size + CHUNK_SIZE - 1) // CHUNK_SIZE
    if frag_count > 32:
        return  # Receiver uint32 bitmask cap; lower JPEG_QUALITY if this fires
    for i in range(frag_count):
        chunk = jpeg_bytes[i*CHUNK_SIZE:(i+1)*CHUNK_SIZE]
        flags = 0x01 if (i == frag_count - 1) else 0x00
        header = struct.pack('<HBBHBB',
                             frame_id, i, frag_count - 1,
                             total_size, flags, device_id)
        sock.sendto(header + chunk, (ip, UDP_PORT))
```

---

## 4. UDP Protocol

### 4.1 Data packet (per-device, port 8888)

8-byte little-endian header + up to 1024 bytes payload.

| Offset | Size | Field            | Description                              |
|--------|------|------------------|------------------------------------------|
| 0      | 2    | `frame_id`       | Frame sequence number (u16)              |
| 2      | 1    | `fragment_index` | Fragment index (0–31)                    |
| 3      | 1    | `fragment_count` | Total fragments minus 1                  |
| 4      | 2    | `frame_size`     | Total JPEG size in bytes                 |
| 6      | 1    | `flags`          | bit0 = last fragment; bit1 reserved      |
| 7      | 1    | `device_id`      | Target device (0–254; 0xFF = broadcast)  |

**Hard limit:** 32 fragments per frame (receiver `uint32_t` bitmask). JPEG ≤ ~32 KB. Sender drops oversize tiles; keep JPEG_QUALITY ≤ 60.

### 4.2 Sync packet (broadcast, port 8889)

```c
typedef struct __attribute__((packed)) {
    uint8_t  magic;                 // 0xAA
    uint8_t  command;               // 0x01 = display frame
    uint16_t frame_id;
    uint32_t display_deadline_us;   // Advisory absolute micros for swap
} SyncPacket;  // 8 bytes
```

Sent 3× with 2 ms spacing for fate diversity.

### 4.3 Heartbeat packet (ESP32 → TD, port 8890)

```c
typedef struct __attribute__((packed)) {
    uint8_t  magic;                       // 0xBB
    uint8_t  device_id;
    uint16_t last_frame_id;
    uint32_t uptime_ms;
    uint32_t free_heap;
    uint16_t complete_frames_last_sec;
    uint16_t dropped_frames_last_sec;
} HeartbeatPacket;  // 16 bytes
```

Sent once per second. TD listener flags any device silent >3 s.

---

## 5. ESP32-S3 Firmware

### 5.1 Task architecture

```
Core 0 (WiFi):
  - WiFi stack (system default; do NOT relocate)
  - UDP receive task (priority 5):
      reads packets, reassembles into active FrameBuffer,
      enqueues complete JPEGs for decode (FreeRTOS queue, depth 2)
  - Heartbeat task (priority 2): 1 Hz

Core 1 (Application):
  - Decode/display task (priority 5):
      dequeue JPEG → JPEGDEC (SIMD) → RGB565 back buffer
      On matching sync: swap buffers, DMA push via LovyanGFX
```

### 5.2 Memory layout

| Buffer                      | Location       | Size    | Notes |
|-----------------------------|----------------|---------|-------|
| Active framebuffer (RGB565) | Internal SRAM  | 150 KB  | `MALLOC_CAP_DMA \| MALLOC_CAP_INTERNAL` |
| Back framebuffer (RGB565)   | Internal SRAM  | 150 KB  | Tight but fits |
| JPEGDEC workspace           | Internal SRAM  | ~20 KB  | SIMD needs internal |
| JPEG RX buffer A            | PSRAM          | 32 KB   | CPU-only reads, OK in PSRAM |
| JPEG RX buffer B            | PSRAM          | 32 KB   |       |

**Do NOT put RGB565 framebuffers in PSRAM.** DMA-from-PSRAM sees 30–40% throughput loss when the decoder also touches PSRAM.

### 5.3 Frame reassembly

```c
#define MAX_FRAME_SIZE 32768
#define CHUNK_SIZE     1024

typedef struct __attribute__((packed)) {
    uint16_t frame_id;
    uint8_t  fragment_index;
    uint8_t  fragment_count;   // stored as count-1
    uint16_t frame_size;
    uint8_t  flags;
    uint8_t  device_id;
} PacketHeader;  // 8 bytes

typedef struct {
    uint16_t frame_id;
    uint8_t  expected_fragments;
    uint8_t  received_count;
    uint32_t received_mask;    // bit i = fragment i received
    uint16_t frame_size;
    uint32_t start_time_ms;
    uint8_t* jpeg_data;        // PSRAM pointer
    bool     complete;
} FrameBuffer;

static FrameBuffer frame_buf[2];
static volatile uint8_t fill_idx    = 0;
static volatile uint8_t display_idx = 1;
```

Per UDP packet:
1. Parse header; drop if `device_id` ≠ MY_ID.
2. If `frame_id` changed: start new frame (reset mask, count, size).
3. If bit already set: duplicate, drop.
4. Copy payload to `fragment_index * CHUNK_SIZE`.
5. Set bit, increment count.
6. If complete: enqueue pointer for decode.
7. Watchdog: discard frames not complete within 100 ms.

### 5.4 Decode & display

`bitbank2/JPEGDEC` with RGB565 output, block-callback mode (16×16 MCUs, DMA each while next decodes). `LovyanGFX` (`LGFX_USE_V1`) for the display. Start SPI at 40 MHz; bench 80 MHz on your specific board before committing.

### 5.5 Per-device display rotation (new for spherical)

Spherical layout means per-device rotation may vary. LovyanGFX `setRotation(0..3)` handles 90° increments:
- Preferred: NVS key `rotation` read at boot, settable at provisioning.
- Alternative: compile flag `-DSCREEN_ROTATION=N` alongside `DEVICE_INDEX`.

Non-90° roll (e.g., screens tilted 30°) must be handled on the TouchDesigner side by pre-rotating the virtual camera's up-vector — the ESP32 can't arbitrary-rotate pixels without full framebuffer reprojection.

### 5.6 Sync / buffer swap

On sync packet:
- `magic` ≠ 0xAA or `command` ≠ 0x01: ignore.
- `frame_id` matches completed back buffer: swap. Honor `display_deadline_us` if usable, else swap immediately.
- No valid back buffer: ignore (keep previous frame).

Implicit fallback: back-buffer frame complete >50 ms with no matching broadcast → swap anyway.

### 5.7 WiFi configuration

```cpp
WiFi.mode(WIFI_STA);
WiFi.config(IPAddress(192,168,4, 101 + DEVICE_INDEX),
            IPAddress(192,168,4, 1),
            IPAddress(255,255,255,0));   // MUST precede WiFi.begin()
WiFi.begin(SSID, PASSWORD);
WiFi.setSleep(false);
esp_wifi_set_ps(WIFI_PS_NONE);
```

No valid frame in 3 s → `WiFi.reconnect()` without reboot.

### 5.8 sdkconfig / platformio.ini

```ini
board = esp32-s3-devkitc-1
framework = arduino, espidf
board_build.mcu = esp32s3
board_build.flash_mode = qio
board_upload.flash_size = 16MB
board_build.psram_type = opi            ; verify at boot
board_build.arduino.memory_type = qio_opi
```

```
CONFIG_ESP32S3_DEFAULT_CPU_FREQ_240=y
CONFIG_ESPTOOLPY_FLASHMODE_QIO=y
CONFIG_SPIRAM_MODE_OCT=y
CONFIG_SPIRAM_SPEED_80M=y
CONFIG_ESP32S3_DATA_CACHE_64KB=y
CONFIG_ESP32S3_DATA_CACHE_LINE_64B=y

CONFIG_ESP_WIFI_STATIC_RX_BUFFER_NUM=16
CONFIG_ESP_WIFI_DYNAMIC_RX_BUFFER_NUM=32
CONFIG_ESP_WIFI_RX_BA_WIN=16
CONFIG_ESP_WIFI_IRAM_OPT=y
CONFIG_ESP_WIFI_RX_IRAM_OPT=y
CONFIG_LWIP_IRAM_OPTIMIZATION=y
CONFIG_LWIP_UDP_RECVMBOX_SIZE=16

CONFIG_COMPILER_OPTIMIZATION_SIZE=y   ; -Os often faster than -O2 on S3
```

Log `esp_psram_get_size()` at boot. If 0 with OCT mode, fall back to `CONFIG_SPIRAM_MODE_QUAD=y`.

### 5.9 Per-device configuration

Each device needs:
- `DEVICE_INDEX` (0..N-1) → determines IP and atlas cell.
- `SCREEN_ROTATION` (0..3) → LovyanGFX rotation offset.

**Pattern A (build-time):** `-DDEVICE_INDEX=N -DSCREEN_ROTATION=R` per env.
**Pattern B (runtime):** single binary, values from NVS. Provision once per device. Preferred at 16+ devices.

---

## 6. Network and Physical Infrastructure

### 6.1 Network

Identical to flat-grid case.
- PC wired (Ethernet) to router; never WiFi.
- Dedicated 2.4 GHz router (Ubiquiti UniFi U6-Lite/Pro or TP-Link EAP610).
- Fixed channel (1, 6, or 11; cleanest per analyzer). 20 MHz HT20. 802.11n only. DTIM = 1. WMM on. No internet uplink.
- Static IPs: router `.1`, PC `.2`, devices `.101`–`.(100+N)`.

### 6.2 Scaling

| Screens | AP strategy                               | fps target |
|---------|-------------------------------------------|------------|
| 10–12   | Single AP                                 | 20         |
| 13–15   | Single AP, JPEG 50 or drop to 15 fps      | 15–20      |
| 16–20   | **Two APs** on ch 1 & 11, PC on switch    | 20         |

### 6.3 Mechanical, power, and RF (new concern for sphere)

**Power.** Each ES3C28P draws ~290 mA over USB-C. Aggregate: 12 screens ≈ 3.5 A, 20 screens ≈ 5.8 A. Options:
- Central USB hub + radial cables — tidy but concentrated load.
- Distributed 5 V bus with per-screen takeoffs — better thermal spread.
- PoE-to-USB splitters if the structure is conductive and you want fewer cable types.

**Cable routing.** Sphere arrangements make routing harder than flat walls. Plan a single "south pole" cable aggregation point and run power + common ground up the inside of the sphere structure. Keep data/control on the outside (if any — this is all WiFi).

**RF placement.** ES3C28P has PCB-only antenna. Screens on the far side of the sphere from the AP have metal (the other screens' shields + PCBs) partially in the path. Place the AP in line-of-sight to as much of the sphere as possible, slightly above and ~2 m away. Measure RSSI at every screen position during bring-up. If any drops below −75 dBm, add a second AP on the opposite side of the sphere.

**Heat.** Twelve ES3C28P modules in close proximity, each ~1.5 W, aggregate ~18 W. Passive airflow through the sphere is usually enough; avoid fully enclosing the structure.

---

## 7. Bring-Up Order

1. **One screen, one camera.** Full pipeline including sync. Measure decode time, SPI transfer time on your specific board. Confirm 80 MHz SPI stable, else 40.
2. **Two screens, two cameras.** Broadcast sync, verify phase-locked swap. Validate calibration mode.
3. **Four screens in a small ring** (not yet spherical). Validate atlas→slice→send pipeline. Add heartbeat.
4. **First spherical rig, 6 screens** using octahedron vertices (±X, ±Y, ±Z). Validates camera math, up-vector convention, pole handling, and physical calibration procedure before you commit to final N.
5. **Full N.** Single AP for N ≤ 12, dual AP for N ≥ 16. Adaptive quality via heartbeat completion rate.

Do not skip steps. Each one reveals a different bottleneck.

---

## 8. Reference Projects

- **EnviralDesign/PxlNode** — TD→UDP→ESP32 for LED strips. TD-side patterns reusable.
- **atomic14/esp32-tv** — WiFi MJPEG→ESP32→TFT via JPEGDEC + DMA. Receiver gold standard.
- **botofancalin/ESP32_Camera_System** — WiFi JPEG→ESP32→ILI9341. Hardware match.
- **dsseng UDP JPEG gist** — minimal chunked-JPEG-over-UDP reference.

---

## 9. Correction Summary

All corrections from prior versions still apply:

1. `numpyArray()` is bottom-left origin → apply `np.flipud()`.
2. 32-fragment ceiling from `uint32_t` bitmask → enforce at sender.
3. Sync redundancy needs temporal spacing (~2 ms) for fate diversity.
4. RGB565 framebuffers in internal SRAM, not PSRAM.
5. `WiFi.config()` must precede `WiFi.begin()`.
6. PSRAM mode is board-dependent; check at boot.
7. **Spherical-specific:** per-device display rotation matters; expose via NVS or build flag.
8. **Spherical-specific:** calibration mode is essential, not optional.
9. **Spherical-specific:** power distribution and RF line-of-sight need explicit planning.

---

## 10. Open Questions / Decisions

- [ ] Final N (10, 12, 16, 20)? Drives distribution math and AP count. **12 or 20 strongly preferred** for optimal geometry.
- [ ] Physical sphere radius? Drives virtual sphere scale and cable length.
- [ ] Virtual object max radius / `fill_factor`? Drives camera FOV.
- [ ] Viewer distance range?
- [ ] Portrait or landscape mounting? Affects FOV math and rotation handling.
- [ ] Single AP or dual AP at launch? Default single at N ≤ 12.
- [ ] Device config: Pattern A (per-device binary) or Pattern B (NVS)? Pattern B preferred at 16+.
- [ ] Screens at the poles: accept up-vector override, or arrange N so no screen sits at a pole (e.g., icosahedron has no axial poles by default)?
- [ ] Cable routing and power distribution strategy?
- [ ] AP placement relative to sphere?

---

## 11. Quick-Reference: Spherical Distribution

| N  | Best distribution        | Notes |
|----|--------------------------|-------|
| 4  | Tetrahedron              | Too few for good illusion |
| 6  | Octahedron (±X,±Y,±Z)    | Good bring-up target (step 4 above) |
| 8  | Cube corners / Fibonacci | Cube is even but coarse |
| 12 | **Icosahedron**          | Mathematically optimal, no axial poles |
| 14 | Fibonacci                | No regular polyhedron |
| 16 | Fibonacci                | No regular polyhedron |
| 18 | Fibonacci                | No regular polyhedron |
| 20 | **Dodecahedron**         | Mathematically optimal |
| 24 | Fibonacci or snub cube   | Getting dense for 2.4 GHz |

12 (icosahedron) and 20 (dodecahedron) are the two geometric sweet spots with perfectly regular distribution. If you have flexibility on N, pick one of these.
