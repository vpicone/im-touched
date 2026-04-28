# Video-Sphere: A Technical Overview

A discrete light-field display made of twelve 2.8" ESP32-S3 modules arranged
on the vertices of an icosahedron. Each module's screen shows what a virtual
camera at that position would see looking inward, so a viewer walking around
the sphere sees the correct perspective of a virtual object floating inside.
TouchDesigner renders the twelve viewpoints, JPEG-encodes each, and streams
them over WiFi UDP at ~15 fps per device.

This document is a soup-to-nuts technical writeup: the data path, the wire
protocol, the firmware architecture, the host-side TouchDesigner code, and
everything we tried that didn't work.

---

## Table of contents

1. **System overview** — the data path, three boundaries
2. **TouchDesigner side** — camera rig, sender, calibration mode
3. **Wire protocol** — packet formats, fragmentation, sync, heartbeat
4. **ESP32-S3 firmware** — task model, memory layout, decode pipeline, display path
5. **Networking & provisioning** — WiFi, NVS, the serial console, MAC discovery
6. **What we tried and the workarounds** — content-dependent JPEG glitches, sync-induced tearing, pure-IDF vs Arduino, and other dead ends
7. **Performance notes**
8. **File map and future work**

---

## 1. System overview

### 1.1 The data path

```
TouchDesigner (Mac)                         WiFi (2.4 GHz)        ESP32-S3 × 12
┌─────────────────────────────────────┐      ┌────────┐      ┌──────────────────┐
│ 12 cameras at icosahedron vertices  │      │        │      │ UDP rx (port     │
│       ↓ each → renderTOP 320×240    │      │        │      │ 8888) reassembly │
│ /project1/sender (Text DAT):        │      │        │      │ in 4-slot PSRAM  │
│   numpyArray(delayed=True)          │      │ touch- │      │ ring             │
│   → uint8 RGB                       │ UDP  │  me    │ UDP  │       ↓          │
│   → cv2.imencode (4:4:4)            │ 8888 │  AP    │ 8888 │ JPEGDEC →        │
│   → fragment <=32 × 1024 B          │ ───► │        │ ───► │ RGB565 back buf  │
│   → sendto each device IP           │      │        │      │ (internal SRAM)  │
│ then broadcast SyncPacket           │ UDP  │        │ UDP  │       ↓          │
│                                     │ 8889 │        │ 8889 │ sync-aware       │
│ /project1/heartbeat:                │ ───► │        │ ───► │ pushImageDMA →   │
│   recvfrom (port 8890)              │      │        │      │ ILI9341 @ 60MHz  │
│   builds device_id → IP map         │ UDP  │        │ UDP  │       ↓          │
│   used by sender for routing        │ 8890 │        │ 8890 │ heartbeat (1Hz   │
│                                     │ ◄─── │        │ ◄─── │ broadcast)       │
└─────────────────────────────────────┘      └────────┘      └──────────────────┘
```

### 1.2 The three boundaries

The system has three places where a clean contract matters:

1. **TouchDesigner → wire**. TD's render output is a float32 OpenGL framebuffer
   with bottom-left origin. We flip it, quantize to uint8, JPEG-encode at
   4:4:4 chroma sampling (forced — see §6), fragment per the wire spec, and
   send.

2. **Wire**. Three packed little-endian structs over UDP: `PacketHeader`
   (data), `SyncPacket` (broadcast frame-display signal), `HeartbeatPacket`
   (telemetry).

3. **Wire → display**. The firmware reassembles fragments in PSRAM, hands
   complete JPEGs to a decode task, blits the decoded RGB565 into an
   internal-SRAM back buffer, and pushes via SPI DMA when a sync packet
   matches.

Each boundary is independent: you could swap TD for any encoder that emits
the same packets, swap WiFi for Ethernet, or swap LovyanGFX for raw
ESP-LCD without touching either side.

---

## 2. TouchDesigner side

### 2.1 The camera rig

12 `cameraCOMP`s placed at icosahedron vertices, each pointing at the origin.
Icosahedron vertices in coordinates (φ = (1+√5)/2):

```
(±1,  ±φ,  0),   (0, ±1,  ±φ),   (±φ,  0, ±1)
```

After scaling by `R / √(1 + φ²)` so they sit on a sphere of radius `R`. The
icosahedron's nice property for our purposes: **none of the normalized y
components exceed 0.95**, so there are no axial poles where the world-Y
up-vector would be parallel to the camera's forward vector. Every camera can
use world-Y as its up reference without special pole-handling code.

The rig is built in TD via `td_execute_python` — once per session, no manual
node editing:

```python
import math

p = op('/project1')
SPHERE_R = 2.5
PHI   = (1.0 + math.sqrt(5.0)) / 2.0
SCALE = SPHERE_R / math.sqrt(1.0 + PHI * PHI)

raw = [
    (-1,  PHI,  0), ( 1,  PHI,  0), (-1, -PHI,  0), ( 1, -PHI,  0),
    ( 0, -1,   PHI),( 0,  1,   PHI),( 0, -1,  -PHI),( 0,  1,  -PHI),
    ( PHI, 0, -1), ( PHI, 0,  1), (-PHI, 0, -1), (-PHI, 0,  1),
]

for i, (rx, ry, rz) in enumerate(raw):
    x, y, z = rx * SCALE, ry * SCALE, rz * SCALE

    cam = p.op(f'cam_{i}') or p.create(cameraCOMP, f'cam_{i}')
    cam.par.tx, cam.par.ty, cam.par.tz = x, y, z
    cam.par.lookat = '/project1/target'
    cam.par.fov    = 45
    cam.par.lookup = 'on'
    cam.par.upx, cam.par.upy, cam.par.upz = 0, 1, 0

    r = p.op(f'render_{i}') or p.create(renderTOP, f'render_{i}')
    r.par.resolutionw = 320
    r.par.resolutionh = 240
    r.par.camera   = f'/project1/cam_{i}'
    r.par.lights   = '/project1/light1'
    r.par.geometry = '/project1/target'
```

The spec (§2.5) suggests compositing all twelve renders into a single atlas
TOP and reading it once per frame via `numpyArray(delayed=True)`. We tried.
Layout TOP behaved unpredictably with `fit=nativeres`, `outputresolution=
custom 1600×480`, and `align=gridrows`/`maxcols=5` — tiles ended up centered,
overlapping, or scattered depending on the exact param order. After two
diagnostic passes (see §6.4), we switched to reading each `render_N` TOP
directly. The bandwidth is identical — 12 × 320×240 == 1×1600×480 — and the
code is simpler.

### 2.2 The sender

The sender lives in `/project1/sender` (Text DAT) and is invoked from
`/project1/sender_exec` (Execute DAT) on every frame-start at TD's cook rate.
It is rate-limited to `TARGET_FPS` (20).

The hot path:

```python
def send_frame():
    global _frame_counter, _last_send_time
    import numpy as np

    now = time.monotonic()
    if now - _last_send_time < MIN_FRAME_INTERVAL * 0.9:
        return
    _last_send_time = now

    calibrating = _is_calibrating()
    fid = _frame_counter & 0xFFFF
    hb = mod('heartbeat')

    for device_id, top_name in enumerate(DEVICE_TOPS):
        ip = hb.get_ip(device_id)
        if ip is None:
            continue                      # no heartbeat from this device yet

        if calibrating:
            tile = _make_calibration_tile(device_id, NUM_DEVICES)
        else:
            arr = op(top_name).numpyArray(delayed=True)
            if arr is None:
                continue
            arr  = np.flipud(arr)         # OpenGL bottom-left → top-left
            tile = (arr[:, :, :3] * 255).astype(np.uint8)

        jpeg = _encode_jpeg_444(tile)
        if jpeg is not None:
            _send_fragmented(jpeg, fid, device_id, ip)

    _send_sync(fid)
    _frame_counter += 1
```

A few things worth pointing out:

- **`numpyArray(delayed=True)`** returns the *previous* cook's framebuffer
  rather than forcing a synchronous re-cook. It avoids stalling TD's render
  loop and gives consistent frame timing even if a render is mid-flight when
  we read.

- **`np.flipud(arr)`** is the spec's central correction (§9.1). TOP framebuffers
  are bottom-origin (OpenGL); the device expects top-origin. Doing the flip
  here keeps every device "right side up" without per-device firmware logic.

- **`hb.get_ip(device_id)`** — the device-id-to-IP routing comes from the
  heartbeat module, which captures the source address of each incoming
  heartbeat. This means we don't need static IPs configured on every device:
  the AP can DHCP whatever it wants and the sender adapts within a second of
  each device coming online. (Spec §6.1 calls for static `192.168.4.(100+id)`;
  we run on `192.168.8.x` with DHCP reservations — see §5.)

### 2.3 JPEG encode at 4:4:4 (forced)

```python
def _encode_jpeg_444(arr_u8_rgb):
    """RGB uint8 -> JPEG bytes, 4:4:4 (JPEGDEC v1.8.4 mis-decodes 4:2:0/4:2:2)."""
    import cv2
    params = [
        int(cv2.IMWRITE_JPEG_QUALITY), JPEG_QUALITY,
        int(cv2.IMWRITE_JPEG_SAMPLING_FACTOR), 0x111111,  # 4:4:4
    ]
    bgr = arr_u8_rgb[:, :, ::-1]
    ok, buf = cv2.imencode('.jpg', bgr, params)
    return buf.tobytes() if ok else None
```

Two unusual things:

- **`cv2.IMWRITE_JPEG_SAMPLING_FACTOR = 0x111111`** forces 4:4:4 chroma
  sampling. By default Pillow uses 4:2:0 below quality=95, which would be the
  obvious bandwidth-friendly choice — but JPEGDEC v1.8.4 on the ESP32-S3
  produces visible content-dependent artifacts decoding 4:2:0 and 4:2:2 JPEGs
  (ghost text rectangles, colored stripes in flat regions). The fix is on the
  encoder side. See §6.2 for the diagnostic walkthrough.

- **`bgr = arr_u8_rgb[:, :, ::-1]`** because OpenCV's encoder expects BGR
  channel order. Reversing the last axis is essentially free (a view, not a
  copy).

The on-wire size at quality=55, 4:4:4, on a typical scene is 4–10 KB per tile.
The 32-fragment ceiling (see §3) corresponds to 32 KB, so we have ~3× headroom.

### 2.4 Calibration mode

Spec §2.6 calls calibration "essential" — when you mount 12 screens on a
sphere there's no canonical "top-left" corner, so it's easy to wire device 5
where device 7 should be. Calibration mode swaps the live render for a per-
device tile that makes mounting errors instantly visible:

```python
def _make_calibration_tile(device_id, num_devices):
    """320x240 uint8 RGB: id digit, hue-coded background, up-arrow."""
    key = (device_id, num_devices)
    if key in _calibration_cache:
        return _calibration_cache[key]
    import numpy as np
    import cv2

    # OpenCV HSV hue is 0..179 (half-degrees).
    hue = int((device_id / max(num_devices, 1)) * 180) % 180
    hsv = np.full((TILE_H, TILE_W, 3), [hue, 200, 220], dtype=np.uint8)
    bgr = cv2.cvtColor(hsv, cv2.COLOR_HSV2BGR)

    # Up-arrow at top-center, with black outline for legibility on any hue.
    cx = TILE_W // 2
    cv2.fillPoly(bgr, [np.array([[cx, 18], [cx-28, 62], [cx+28, 62]],
                                dtype=np.int32)], (0, 0, 0))
    cv2.fillPoly(bgr, [np.array([[cx, 24], [cx-22, 60], [cx+22, 60]],
                                dtype=np.int32)], (255, 255, 255))
    cv2.rectangle(bgr, (cx-9, 60), (cx+9, 96), (0, 0, 0), -1)
    cv2.rectangle(bgr, (cx-6, 60), (cx+6, 92), (255, 255, 255), -1)

    # Big device-id digit, white-on-black for legibility on any hue.
    text = str(device_id)
    font, scale, thick = cv2.FONT_HERSHEY_SIMPLEX, 5.0, 8
    (tw, th), _ = cv2.getTextSize(text, font, scale, thick)
    tx, ty = (TILE_W - tw) // 2, (TILE_H + th) // 2 + 15
    cv2.putText(bgr, text, (tx, ty), font, scale, (0, 0, 0),     thick + 6, cv2.LINE_AA)
    cv2.putText(bgr, text, (tx, ty), font, scale, (255, 255, 255), thick,    cv2.LINE_AA)

    rgb = cv2.cvtColor(bgr, cv2.COLOR_BGR2RGB)
    _calibration_cache[key] = rgb
    return rgb
```

The toggle is a custom `Toggle` parameter on a `baseCOMP` named `controls`,
appended via `appendCustomPage('Sphere').appendToggle('Calibrate', ...)`.
The sender polls it every frame at near-zero cost. Per-device tiles are
cached after first construction so calibration mode has the same per-frame
cost as live rendering (~6 ms for 12 tiles).

### 2.5 Heartbeat listener

`/project1/heartbeat` (Text DAT, drained from `/project1/heartbeat_exec` on
every frame-start) maintains two pieces of state:

- A **`device_id → src_ip`** map. The sender consults this for routing; rows
  appear in `/project1/hb_table` as devices come online.
- A **last-heard-timestamp** per device. Anything older than 3 s flips its
  `status` cell to `offline`.

The socket is non-blocking and drained up to 64 packets per frame to bound
work in case a backlog forms. Critical bit:

```python
def poll():
    sock = _get_sock()
    tbl  = op('hb_table')
    now  = time.monotonic()

    for _ in range(64):
        try:
            data, src = sock.recvfrom(64)
        except BlockingIOError:
            break
        if len(data) < HB_SIZE or data[0] != HB_MAGIC:
            continue
        _, dev_id, last_fid, uptime, heap, cf, df = struct.unpack(HB_STRUCT,
                                                                  data[:HB_SIZE])
        r = _ensure_row(tbl, dev_id)
        tbl[r, 1] = str(last_fid); tbl[r, 2] = str(uptime); tbl[r, 3] = str(heap // 1024)
        tbl[r, 4] = str(cf);       tbl[r, 5] = str(df);    tbl[r, 6] = src[0]
        _last_seen[dev_id] = now
        _ip_for[dev_id]    = src[0]
```

Note the deliberate use of a non-blocking socket with a hard packet-budget
loop. In TD, all `op()` calls are main-thread-only, so the easy path of "spawn
a Python thread" doesn't work — we have to drain inline, but bounded so we
never miss a frame even under packet bursts.

---

## 3. Wire protocol

Three packed little-endian structs, three UDP ports.

### 3.1 Data (port 8888)

8-byte header + up to 1024 B JPEG fragment payload. Stored & sent
little-endian throughout:

```c
struct __attribute__((packed)) PacketHeader {
    uint16_t frame_id;          // 0..65535, wraps freely
    uint8_t  fragment_index;    // 0..31
    uint8_t  fragment_count;    // (count - 1), so receiver decodes 1..32
    uint16_t frame_size;        // total JPEG byte count
    uint8_t  flags;             // bit0 = last fragment
    uint8_t  device_id;         // 0..254, 0xFF = broadcast
};
static_assert(sizeof(PacketHeader) == 8, "PacketHeader must be 8 bytes");
```

The hard limit of 32 fragments is dictated by the receiver's `uint32_t`
received-bitmask. At 1024 B/fragment that's 32 KB max JPEG; the firmware
drops oversize frames silently. The sender enforces the same limit:

```python
def _send_fragmented(jpeg_bytes, frame_id, device_id, ip):
    total = len(jpeg_bytes)
    frag_count = (total + CHUNK_SIZE - 1) // CHUNK_SIZE
    if frag_count > 32:
        debug(f'dev{device_id} tile too large: {total}B -> {frag_count} frags')
        return
    sock = _get_sock()
    for i in range(frag_count):
        chunk = jpeg_bytes[i*CHUNK_SIZE:(i+1)*CHUNK_SIZE]
        flags = 0x01 if i == frag_count - 1 else 0x00
        hdr = struct.pack('<HBBHBB',
                          frame_id, i, frag_count - 1,
                          total, flags, device_id)
        try:
            sock.sendto(hdr + chunk, (ip, UDP_PORT))
        except OSError:
            return  # host unreachable / phantom device
```

`<HBBHBB` matches `PacketHeader` byte-for-byte, in order.

### 3.2 Sync (broadcast, port 8889)

```c
struct __attribute__((packed)) SyncPacket {
    uint8_t  magic;                 // 0xAA
    uint8_t  command;               // 0x01 = display frame
    uint16_t frame_id;
    uint32_t display_deadline_us;   // advisory absolute micros for swap
};
```

Spec §4.2 calls for 3× sends with 2 ms spacing for fate diversity. We send
once per frame because `time.sleep(2 ms)` inside TD's main thread visibly
freezes the UI. Sync correctness on the receiver is forgiving enough that
single-send works fine (see §4.6).

### 3.3 Heartbeat (devices → host, port 8890, 1 Hz)

```c
struct __attribute__((packed)) HeartbeatPacket {
    uint8_t  magic;                        // 0xBB
    uint8_t  device_id;
    uint16_t last_frame_id;
    uint32_t uptime_ms;
    uint32_t free_heap;
    uint16_t complete_frames_last_sec;
    uint16_t dropped_frames_last_sec;
};
```

Sent to `INADDR_BROADCAST` so the host doesn't need to advertise an address,
and any device on the LAN can use it for ad-hoc diagnostics. The host
captures the source address from `recvfrom` to populate the `device_id → IP`
map.

---

## 4. ESP32-S3 firmware

The firmware is **pure ESP-IDF** (ESP-IDF 5.4.1), compiled via
[pioarduino](https://github.com/pioarduino/platform-espressif32) — a
PlatformIO platform that tracks recent IDF releases. We started with the
spec's `framework = arduino, espidf` dual-framework and bailed when the
managed-components cascade went sideways (see §6.1). All Arduino-style code
became IDF-style: `setup()`/`loop()` → `app_main()`, `Serial.printf` →
`ESP_LOGI`, `WiFi.h` → `esp_wifi_*`, etc.

### 4.1 Hardware

| Component        | Detail                                            |
|------------------|---------------------------------------------------|
| MCU              | ESP32-S3 (Xtensa LX7 dual-core @ 240 MHz)        |
| Flash            | 16 MB QIO                                         |
| PSRAM            | 8 MB octal SPI ("OPI") @ 80 MHz                  |
| Display          | ILI9341V 240×320 IPS, 16-bit RGB565, SPI         |
| Module           | LCDWIKI ES3C28P                                   |

Datasheet pin map for the display:

```
CS   = GPIO10     DC   = GPIO46     SCLK = GPIO12
MOSI = GPIO11     MISO = GPIO13     BL   = GPIO45 (high = on)
RST  = shared with CHIP_PU (main chip reset, not separately driven)
```

GPIO 10/11/12/13 are the S3's FSPI IOMUX pins, which means SPI2 can drive
them directly (no GPIO matrix), allowing higher clock rates than the matrix
would.

### 4.2 Boot / `app_main`

```cpp
extern "C" void app_main(void) {
    esp_err_t nvs_ret = nvs_flash_init();
    if (nvs_ret == ESP_ERR_NVS_NO_FREE_PAGES ||
        nvs_ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ESP_ERROR_CHECK(nvs_flash_init());
    }

    ESP_LOGI(TAG, "boot. psram=%u bytes", (unsigned)esp_psram_get_size());

#if CFG_FROM_NVS
    if (!nvs_config::load(g_cfg)) {
        g_cfg.device_index = 0;
        g_cfg.screen_rotation = 1;
    }
#else
    g_cfg.device_index    = DEVICE_INDEX;
    g_cfg.screen_rotation = SCREEN_ROTATION;
#endif

    if (!display_driver::init()) { ESP_LOGE(TAG, "display init failed"); return; }
    if (!frame_buffer::init())   { ESP_LOGE(TAG, "frame buffer init failed"); return; }
    display_driver::show_test_pattern();

    // Start the provisioning console FIRST so a misprovisioned device can be
    // re-provisioned even if WiFi never connects.
    provisioning::start();

    wifi_setup::begin();

    TaskHandle_t decode_task = jpeg_decode::start();
    sync_ctl::start(decode_task);
    udp_receive::start();
    heartbeat::start();

    while (true) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
```

Two boot-order details that took experiments to get right:

- **PSRAM is logged early.** If `esp_psram_get_size()` returns 0 we know
  PSRAM init failed — the most common cause is `CONFIG_SPIRAM_MODE_OCT` set
  on a board that's actually QUAD. We left the log line as the sanity check
  even though we know our boards are octal.

- **Provisioning starts before WiFi.** `wifi_setup::begin()` blocks for up
  to 30 s waiting for association; if it times out, we still need a way
  to re-provision the device by serial. So provisioning's stdin parser task
  is the last thing app_main starts before the blocking WiFi call.

### 4.3 Task model

| Task                | Core | Priority | Stack | Responsibility                        |
|---------------------|------|----------|-------|---------------------------------------|
| `udp_rx`            | 0    | 5        | 4 KB  | recvfrom 8888 + reassembly            |
| `sync`              | 0    | 5        | 4 KB  | recvfrom 8889 + notify decode_task    |
| `hb`                | 0    | 2        | 4 KB  | sendto 8890 every 1000 ms             |
| `prov`              | 0    | 1        | 4 KB  | fgets(stdin) command parser          |
| `jpeg`              | 1    | 5        | 8 KB  | dequeue + JPEGDEC + sync_ctl::wait_and_present |
| WiFi driver         | 0    | 23       | (sys) | (managed by ESP-IDF)                  |

Core 0 is "everything network/control"; Core 1 is dedicated to JPEG decode +
display so it never has to compete with the WiFi stack.

### 4.4 Memory layout

```
Internal SRAM (~330 KB total available):
    150 KB  RGB565 back buffer  (MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL)
     ~5 KB  task stacks, FreeRTOS structs, LGFX state
    rest    free for ESP-IDF

PSRAM (8 MB octal, cached behind MMU):
    4 × 32 KB = 128 KB   reassembly ring (MALLOC_CAP_SPIRAM)
    rest                  free for app heap
```

Two design decisions in this layout are non-obvious:

- **Back buffer in internal SRAM, not PSRAM.** Spec §5.2 — "DMA-from-PSRAM
  sees 30–40 % throughput loss when the decoder also touches PSRAM." The
  back buffer is read by the SPI DMA engine and written by the decode task;
  if both went through PSRAM cache they'd contend. Internal SRAM is
  uncached (no MMU mapping for DMA-capable allocations) so writes are
  immediately visible to DMA.

- **Reassembly buffers in PSRAM.** They're written sequentially by the UDP
  RX task and read sequentially by JPEGDEC's openRAM cursor — no random
  access. PSRAM is more than fast enough for that pattern, and we don't
  want to spend internal SRAM on 32 KB × N buffers.

### 4.5 The reassembly ring (UDP → decode)

The fundamental ordering invariant: **the decode task must never read a
buffer the UDP task is currently writing**. A naïve double-buffer (2 slots)
isn't enough — when decode runs slower than UDP RX (which is our case at
20 fps in vs ~16 fps out), the fill pointer cycles back to the slot the
decoder is still reading.

We use a 4-slot ring:

```cpp
namespace frame_buffer {
constexpr int NUM_SLOTS = 4;

static uint8_t* s_buf[NUM_SLOTS] = {};
static volatile uint8_t s_fill_idx = 0;

bool init() {
    for (int i = 0; i < NUM_SLOTS; ++i) {
        s_buf[i] = (uint8_t*)heap_caps_malloc(MAX_FRAME_SIZE, MALLOC_CAP_SPIRAM);
        if (!s_buf[i]) return false;
    }
    return true;
}

uint8_t* fill_buffer() { return s_buf[s_fill_idx]; }

uint8_t* flip() {
    uint8_t* prev = s_buf[s_fill_idx];
    s_fill_idx = (s_fill_idx + 1) % NUM_SLOTS;
    return prev;
}
}  // namespace frame_buffer
```

Why 4? At any given time, the system can have:

- 1 slot being **filled** by the UDP RX task,
- up to **queue-depth** slots **queued** for decode (we use `xQueueCreate(2, ...)`),
- 1 slot **being decoded** by the decode task.

Total in-flight = `1 + 2 + 1 = 4` slots. With exactly 4 slots, the fill
pointer never overlaps with anything in use. Increase queue depth → increase
slot count to match.

The UDP RX task, in its hot path:

```cpp
const uint8_t*  payload = pkt + sizeof(PacketHeader);
const int       plen    = n - (int)sizeof(PacketHeader);
const uint32_t  offset  = (uint32_t)h->fragment_index * CHUNK_SIZE;
if (offset + plen > cur_size) continue;
memcpy(frame_buffer::fill_buffer() + offset, payload, plen);

cur_mask |= (1UL << h->fragment_index);
cur_received++;

if (cur_received == cur_expected) {
    // Hand the filled buffer to the decoder and flip to the other slot
    // so subsequent fragments don't clobber in-flight decode.
    uint8_t* finished = frame_buffer::flip();
    jpeg_decode::JpegMsg msg = { finished, cur_size, cur_id };
    if (xQueueSend(s_queue, &msg, 0) != pdTRUE) {
        heartbeat::note_dropped_frame();   // decoder can't keep up
    }
    cur_live = false;
}
```

A few notes on the UDP path:

- **Per-frame state** (`cur_id`, `cur_mask`, `cur_received`, etc.) lives in
  task-local scope, not globals. Only one task touches them.

- **`if (cur_mask & bit) continue;`** drops duplicate fragments without
  writing to the buffer — important because UDP can deliver duplicates,
  particularly under contention.

- **Stale-frame detection.** A frame whose first packet arrived more than
  100 ms ago is abandoned even if some fragments are still pending — this
  keeps a half-arrived frame from blocking the next one indefinitely:

  ```cpp
  const bool stale = cur_live && (now_us - cur_start_us) > 100000;
  if (!cur_live || h->frame_id != cur_id || stale) {
      // start fresh
  }
  ```

- **`xQueueSend(..., 0)`** with timeout=0 means "drop on full" rather than
  block. Dropping is correct — we don't want to stall the RX loop and miss
  later fragments.

### 4.6 The decode pipeline

```cpp
static void decode_task(void*) {
    for (;;) {
        jpeg_decode::JpegMsg msg;
        if (xQueueReceive(s_queue, &msg, portMAX_DELAY) != pdTRUE) continue;

        if (!s_jpeg.openRAM(msg.data, msg.size, jpeg_draw)) {
            ESP_LOGW(TAG, "openRAM failed (size=%lu)", (unsigned long)msg.size);
            heartbeat::note_dropped_frame();
            continue;
        }
        s_jpeg.setPixelType(RGB565_BIG_ENDIAN);

        const int ok = s_jpeg.decode(0, 0, 0);
        s_jpeg.close();

        if (!ok) {
            heartbeat::note_dropped_frame();
            continue;
        }

        sync_ctl::wait_and_present(msg.frame_id);

        heartbeat::note_complete_frame();
        heartbeat::note_last_frame_id(msg.frame_id);
    }
}
```

`JPEGDEC` is bitbank2's pure-C MCU JPEG library. Two choices that look
arbitrary but matter:

- **`setPixelType(RGB565_BIG_ENDIAN)`**. JPEGDEC writes one of two byte
  orderings into the pixel buffer. LovyanGFX's `pushImageDMA` for ILI9341,
  with our bus config, expects bytes in panel-native order — which is
  big-endian RGB565. If we used `RGB565_LITTLE_ENDIAN` (host CPU native
  order), pushImageDMA would byte-swap on the wire, but our buffer is
  pre-swapped, so we'd see colors that look "almost right but rotated"
  — see §6.5.

- **`jpeg_draw` is the per-block callback** JPEGDEC invokes. Our
  implementation copies decoded pixels straight into the back buffer with no
  intermediate scratch:

  ```cpp
  static int jpeg_draw(JPEGDRAW* d) {
      uint16_t* dst_base = display_driver::back_buffer();
      if (!dst_base) return 0;
      const int stride = TILE_W;
      for (int y = 0; y < d->iHeight; ++y) {
          const int dy = d->y + y;
          if (dy < 0 || dy >= TILE_H) continue;
          uint16_t* dst = dst_base + dy * stride + d->x;
          uint16_t* src = d->pPixels + y * d->iWidth;
          int w = d->iWidthUsed;
          if (d->x + w > TILE_W) w = TILE_W - d->x;
          if (w > 0) memcpy(dst, src, w * sizeof(uint16_t));
      }
      return 1;
  }
  ```

  `iWidth` is the buffer pitch (which JPEGDEC sets to `iMCUCount * mcuCX`,
  e.g. 128 for 16×16 4:2:0 MCUs); `iWidthUsed` is the clipped valid pixel
  count for the right edge of the image. Using `iWidthUsed` for the
  copy length and `iWidth` for the source stride is exactly what JPEGDEC's
  documentation prescribes, but is easy to get backwards on first attempt.

### 4.7 Sync-aware present

The naïve flow ("present immediately after decode") works for one device but
breaks coherence across many: each board's decode finishes at slightly
different times, so the same frame appears on different screens at
different moments. The spec's solution (§5.6) is the sync packet — every
frame the host broadcasts a `SyncPacket(frame_id)` and devices swap when
their decoded frame matches.

Our implementation is permissive about sync arrival timing:

```cpp
void wait_and_present(uint16_t frame_id) {
    // Until we've ever seen a sync packet, don't wait — this keeps single-
    // device bring-up at full speed.
    if (!s_sync_ever) {
        display_driver::present();
        return;
    }

    // Signed 16-bit delta handles frame_id wraparound.  If sync is already at
    // or past us, present immediately — waiting for a sync that already
    // happened would just add latency and push decode into buffer-overrun.
    const int16_t diff = (int16_t)(s_last_frame_id - frame_id);
    if (diff >= 0) {
        display_driver::present();
        return;
    }

    // Sync hasn't caught up yet — wait briefly.
    const int64_t deadline_us = esp_timer_get_time() + 50 * 1000;
    for (;;) {
        const int64_t remaining_us = deadline_us - esp_timer_get_time();
        if (remaining_us <= 0) break;
        const uint32_t wait_ticks = pdMS_TO_TICKS((remaining_us + 999) / 1000);
        ulTaskNotifyTake(pdTRUE, wait_ticks ? wait_ticks : 1);
        const int16_t d = (int16_t)(s_last_frame_id - frame_id);
        if (d >= 0) break;
    }
    display_driver::present();
}
```

The signed-int16 delta handles `frame_id` wraparound (every ~55 minutes at
20 fps): `(int16_t)(0x0001 - 0xFFFE) == 3`, which correctly means "sync is
3 frames ahead of decode."

This looks like a small detail, but the **"sync past us = present
immediately"** behavior was the difference between "works" and "tearing
constantly" once sync was wired up — see §6.3. The decode task is slower
than the host's send rate (60 ms per frame vs 50 ms), so by the time decode
finishes frame N, the sync for frame N+3 has typically already arrived.
Waiting for "exactly N" means timing out 50 ms every frame.

The `xTaskNotifyGive` pattern is a single-bit cross-task wakeup primitive
(faster and lighter-weight than a semaphore for our single-consumer case):

```cpp
// in sync_task, when a SyncPacket arrives:
s_last_frame_id = pkt.frame_id;
s_sync_ever = true;
if (s_decode_task) xTaskNotifyGive(s_decode_task);
```

### 4.8 Display path (LovyanGFX + DMA)

LovyanGFX (`LGFX_USE_V1`) abstracts over a half-dozen panel controllers and
bus types. Our config:

```cpp
class LGFX : public lgfx::LGFX_Device {
    lgfx::Panel_ILI9341 _panel;
    lgfx::Bus_SPI       _bus;
    lgfx::Light_PWM     _light;
public:
    LGFX() {
        {   auto cfg = _bus.config();
            cfg.spi_host    = SPI2_HOST;
            cfg.spi_mode    = 0;
            cfg.freq_write  = 60000000;   // 80 MHz tears occasionally
            cfg.freq_read   = 16000000;
            cfg.dma_channel = SPI_DMA_CH_AUTO;
            cfg.pin_sclk    = 12; cfg.pin_mosi = 11;
            cfg.pin_miso    = 13; cfg.pin_dc   = 46;
            _bus.config(cfg);
            _panel.setBus(&_bus);
        }
        {   auto cfg = _panel.config();
            cfg.pin_cs   = 10; cfg.pin_rst = -1; cfg.pin_busy = -1;
            cfg.panel_width = 240; cfg.panel_height = 320;
            cfg.invert    = true;   // IPS variants typically need inversion
            cfg.rgb_order = false;
            cfg.readable  = false;
            _panel.config(cfg);
        }
        {   auto cfg = _light.config();
            cfg.pin_bl = 45; cfg.invert = false;
            cfg.freq   = 20000; cfg.pwm_channel = 7;
            _light.config(cfg);
            _panel.setLight(&_light);
        }
        setPanel(&_panel);
    }
};
```

`SPI2_HOST` is the FSPI peripheral; `SPI_DMA_CH_AUTO` lets LGFX pick. The
`freq_write = 60 MHz` is benched — see §6.6.

The present path:

```cpp
void present() {
    if (!s_back) return;
    s_lcd.startWrite();
    s_lcd.pushImageDMA(0, 0, TILE_W, TILE_H, s_back);
    s_lcd.endWrite();
    // Wait here rather than at the start of next present — we only have one
    // back buffer, so decode must not begin until DMA is done reading it.
    s_lcd.waitDMA();
}
```

`pushImageDMA` is asynchronous: it kicks off the DMA transfer and returns.
`endWrite` releases the bus lock but doesn't wait. Without `waitDMA()`, the
decode task would loop straight back to `xQueueReceive`, dequeue the next
frame, and start writing the back buffer **while DMA is still reading it**
— producing tearing in whichever rows DMA hadn't reached yet.

`waitDMA()` here makes the path synchronous. The only cost is that decode
and DMA can't overlap, which means our per-frame budget is `decode + DMA =
~30 + ~30 = 60 ms` (16 fps) instead of `max(decode, DMA) = ~30 ms` (33 fps).
True overlap would need a second back buffer (300 KB total in internal SRAM
— very tight at our 330 KB budget).

### 4.9 Bus / config / partitions

**`platformio.ini`** (truncated):

```ini
[env]
platform = https://github.com/pioarduino/platform-espressif32/releases/...
board = esp32-s3-devkitc1-n16r8       ; 16 MB QIO + 8 MB OPI PSRAM
framework = espidf

board_build.psram_type = opi
board_build.flash_mode = qio
board_upload.flash_size = 16MB
board_build.partitions = partitions.csv

lib_deps =
    lovyan03/LovyanGFX@^1.1.16
; JPEGDEC is vendored under firmware/lib/JPEGDEC/ — see §6.7.
```

**`sdkconfig.defaults`** (the non-default parts):

```ini
CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ_240=y
CONFIG_ESPTOOLPY_FLASHMODE_QIO=y
CONFIG_ESPTOOLPY_FLASHSIZE_16MB=y

CONFIG_SPIRAM=y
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

CONFIG_COMPILER_OPTIMIZATION_SIZE=y
CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG=y
```

The WiFi RX tuning increases buffer counts and pulls the WiFi/lwIP fast
paths into IRAM. `-Os` is genuinely faster than `-O2` on the S3 because it
keeps more code in IRAM and reduces I-cache pressure — counter-intuitive
but documented.

`CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG=y` routes `printf`/`ESP_LOG` to the
S3's native USB-Serial-JTAG bridge — the same physical USB-C port the user
plugs in for power. This is what lets `tools/provision_device.py` talk to
the firmware over the same cable that powers it.

---

## 5. Networking & provisioning

### 5.1 NVS-backed device config

Each board has the *same* binary; what differs is two bytes in NVS:

```cpp
namespace nvs_config {

bool load(DeviceConfig& out) {
    nvs_handle_t h;
    if (nvs_open("vs", NVS_READONLY, &h) != ESP_OK) return false;
    uint8_t idx = 0, rot = 1;
    esp_err_t e1 = nvs_get_u8(h, "dev_idx", &idx);
    esp_err_t e2 = nvs_get_u8(h, "rot", &rot);
    nvs_close(h);
    if (e1 != ESP_OK || e2 != ESP_OK) return false;
    out.device_index = idx; out.screen_rotation = rot;
    return true;
}

bool store(const DeviceConfig& cfg) {
    nvs_handle_t h;
    if (nvs_open("vs", NVS_READWRITE, &h) != ESP_OK) return false;
    bool ok = nvs_set_u8(h, "dev_idx", cfg.device_index)    == ESP_OK
           && nvs_set_u8(h, "rot",     cfg.screen_rotation) == ESP_OK
           && nvs_commit(h)                                 == ESP_OK;
    nvs_close(h);
    return ok;
}

}
```

Spec §5.9 calls this "Pattern B" (single binary, runtime config) and prefers
it over "Pattern A" (per-device build) once you have more than ~16 devices.
With 12, either works, but Pattern B avoids 12 separate build envs and
re-flash cycles when you adjust shared code.

### 5.2 The provisioning console

A small task that reads lines from `stdin` (which, with `CONFIG_ESP_CONSOLE_
USB_SERIAL_JTAG=y`, is the USB-C port). Two commands: `prov <idx> <rot>`
and `get`. Both echo `OK:` or `ERR:` lines that the host parses.

```cpp
static void prov_task(void*) {
    char line[64];
    for (;;) {
        if (!fgets(line, sizeof(line), stdin)) {
            vTaskDelay(pdMS_TO_TICKS(50));
            continue;
        }
        // Strip trailing newline.
        size_t n = strlen(line);
        while (n > 0 && (line[n-1] == '\n' || line[n-1] == '\r')) line[--n] = 0;
        if (n == 0) continue;

        unsigned idx, rot;
        if (sscanf(line, "prov %u %u", &idx, &rot) == 2) {
            if (idx > 254 || rot > 3) { printf("ERR: idx<=254 rot<=3\n"); continue; }
            DeviceConfig cfg = { (uint8_t)idx, (uint8_t)rot };
            if (!nvs_config::store(cfg)) { printf("ERR: nvs_store failed\n"); continue; }
            char mac[18];
            format_mac(mac);
            printf("OK: stored idx=%u rot=%u mac=%s; rebooting\n", idx, rot, mac);
            fflush(stdout);
            vTaskDelay(pdMS_TO_TICKS(100));
            esp_restart();
        } else if (strcmp(line, "get") == 0) {
            char mac[18];
            format_mac(mac);
            printf("OK: idx=%u rot=%u mac=%s\n",
                   g_cfg.device_index, g_cfg.screen_rotation, mac);
            fflush(stdout);
        } else {
            printf("ERR: unknown command '%s'\n", line);
        }
    }
}

static void format_mac(char* out) {
    uint8_t mac[6] = {0};
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    snprintf(out, 18, "%02X:%02X:%02X:%02X:%02X:%02X",
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
}
```

`esp_read_mac(mac, ESP_MAC_WIFI_STA)` reads the chip's STA MAC directly from
the eFuse without requiring WiFi to be initialized — important because we
want the provisioning console up *before* WiFi tries to associate.

### 5.3 Host-side provisioning tool

```python
def send_line(port, line, expect_prefix='OK', timeout=5.0):
    with serial.Serial(port, 115200, timeout=0.3) as s:
        s.reset_input_buffer()
        s.write((line + '\n').encode())
        s.flush()
        deadline = time.time() + timeout
        buf = b''
        while time.time() < deadline:
            chunk = s.read(512)
            if chunk:
                buf += chunk
                for ln in buf.splitlines(True):
                    if ln.endswith(b'\n'):
                        text = ln.decode('utf-8', errors='replace').strip()
                        if text.startswith('ERR:') or text.startswith('OK:'):
                            print(text)
                            return text
        return None
```

The flow per board, end-to-end:

```
$ pio run -e device_runtime -t upload --upload-port /dev/cu.usbmodem21101
$ ./tools/provision_device.py --port /dev/cu.usbmodem21101 \
      --device-index 7 --rotation 1
OK: stored idx=7 rot=1 mac=44:1B:F6:CE:5A:88; rebooting
```

The MAC echoed in the OK line is what we then enter in the router's DHCP
reservation table.

### 5.4 IP routing (DHCP reservations + heartbeat discovery)

Spec §6.1 calls for static IPs `192.168.4.(100 + device_id)`. We support
that path behind a build flag:

```cpp
#ifdef WIFI_USE_STATIC_IP
    esp_netif_dhcpc_stop(s_netif);
    esp_netif_ip_info_t ip_info = {};
    char ip_str[16];
    snprintf(ip_str, sizeof(ip_str), "192.168.4.%u",
             (unsigned)(IP_DEVICE_BASE + g_cfg.device_index));
    esp_netif_str_to_ip4(ip_str,         &ip_info.ip);
    esp_netif_str_to_ip4("192.168.4.1",  &ip_info.gw);
    esp_netif_str_to_ip4("255.255.255.0",&ip_info.netmask);
    ESP_ERROR_CHECK(esp_netif_set_ip_info(s_netif, &ip_info));
#endif
```

But for the actual installation, we run on a dedicated AP ("touch-me") with
**DHCP reservations per MAC** — same effective static-IP behavior, no
firmware rebuild required when adding a device. Combined with TD's heartbeat
listener auto-populating `device_id → IP`, the system is fully self-routing:
plug a board in, its heartbeat registers it within a second, the sender
starts targeting its current IP. Power-cycle the AP and everyone reconnects
without a firmware change.

---

## 6. What we tried and the workarounds

This is the section that exists because the project actually got built. Skip
to whichever subsection sounds relevant.

### 6.1 Arduino-as-IDF-component → pure ESP-IDF

The project spec recommends `framework = arduino, espidf` (Arduino-as-IDF-
component). We tried it and bailed.

The first failure was `CONFIG_FREERTOS_HZ=1000` (Arduino requires it; IDF
defaults to 100). Easy fix.

The next was that the upstream `pioarduino/platform-espressif32` ships
`arduino-esp32`'s `idf_component.yml`, which transitively pulls in:
`esp_insights`, `esp_rainmaker`, `esp_diagnostics`, `esp_modem`, `network_
provisioning`, `qrcode`, `esp-dsp`, `esp-modbus`, `esp-sr`, `esp-zboss-lib`,
`esp-zigbee-lib`, `libsodium`, `cbor`, `chmorgan__esp-libhelix-mp3`,
`joltwallet__littlefs`, `mdns`, `rmaker_common`, ...

`esp_insights` in particular triggered a CMake bug where its
`target_add_binary_data("server_certs/https_server.crt", TEXT)` call
generated a build target whose dependency path was constructed wrong:

```
*** [.pio/build/device_runtime/.pio/build/device_runtime/https_server.crt.S.o]
    Source `.pio/build/device_runtime/https_server.crt.S' not found
```

(Note the duplicated `.pio/build/device_runtime/` in the target path — a
path-construction bug in pioarduino's CMake glue.) We tried `EXCLUDE_
COMPONENTS` via `cmake_extra_args`, then via a project-level
`CMakeLists.txt`. Neither cleanly excluded `esp_insights`.

We stopped fighting it and dropped to `framework = espidf` with
LovyanGFX/JPEGDEC adapted to pure-IDF. Total firmware shrank from ~780 KB
(with ~26 managed components) to ~280 KB. No Arduino dependencies anywhere.

The user-facing rules-of-thumb that came out of this:

- Default to pure IDF on ESP32 projects unless you genuinely need an
  Arduino-only library.
- Vendor third-party libraries with weird metadata into `lib/` rather than
  fighting LDF.

### 6.2 JPEGDEC + 4:2:0 = visual glitches; force 4:4:4

Pillow's default JPEG subsampling at `quality<95` is 4:2:0 (chroma channels
are half-resolution in both axes — 75% bandwidth savings). At quality=95 it
switches to 4:4:4 (no subsampling).

Using Pillow's defaults, JPEGDEC v1.8.4 produced visible content-dependent
artifacts:

- Flat gray regions showed colored horizontal stripes
- Sharp text edges had ghost-rectangle replicas to the right
- Solid-color JPEGs decoded perfectly

The diagnostic ladder that pinned it down:

1. Filled the back buffer directly (skipping JPEGDEC) with horizontal
   color bands and DMA-pushed → clean. The DMA path is fine.
2. Logged every `JPEGDRAW` callback's `(x, y, iWidth, iHeight)` — 45
   callbacks for a 320×240 4:2:0 image, all with sane coordinates.
3. Replaced the per-strip `memcpy(dst, src, ...)` with `memset` to a
   strip-coded color (red for x=0, green for x=128, blue for x=256) →
   three clean vertical columns. So strip *placement* is correct.
4. So the bug is in *the decoded pixels themselves*. Sent a solid-color
   JPEG → clean. Sent the original test image at `quality=95` (4:4:4) →
   clean. Sent at `quality=95, subsampling=2` (forced 4:2:0) → glitches.
   Conclusion: JPEGDEC v1.8.4's 4:2:0 decode path has a bug.

We force 4:4:4 on the encoder. The bandwidth cost is real (~30% larger
files) but well within our 32 KB/frame ceiling, and the artifacts are
unacceptable.

### 6.3 Sync packet → bottom-half tearing

When we wired sync handling, tearing came back — but only on the **bottom
half** of the screen, and only when content was changing (a static repeated
JPEG was clean; the live-rendered torus tore).

The first hypothesis was a UDP/decode race: maybe duplicated sync packets
were causing the RX task to re-fill the same buffer mid-decode. Logging
ruled that out (one "new frame" per `frame_id`, no duplicates).

The actual cause: our send rate (20 fps from TD) is faster than our decode
rate (16 fps). With sync waits enabled, every frame's `wait_and_present`
*timed out*, because by the time decode finished frame N, sync packets for
frames N+1, N+2, N+3 had already arrived and overwritten `s_last_frame_id`
to a value greater than N. Waiting 50 ms for "exactly N" never matched.

The 50 ms-per-frame timeout pushed the decoder so far behind that the
4-slot reassembly ring overflowed and the UDP RX task started overwriting
slots whose JPEGs were still mid-decode → tearing in the rows decode
hadn't reached yet.

The fix is in §4.7: signed `int16_t` delta, present immediately if sync is
already at-or-past us. Once that's in, decode keeps up, the ring doesn't
overflow, and the screen is clean.

### 6.4 Layout TOP atlas → per-render-TOP read

Spec §2.5 wants a single atlas TOP composited from N renders, read once per
frame. We tried `layoutTOP`:

```python
lay = p.create(layoutTOP, 'atlas')
lay.par.outputresolution = 'custom'
lay.par.resolutionw = 1600
lay.par.resolutionh = 480
lay.par.fit         = 'nativeres'
lay.par.align       = 'gridrows'
lay.par.maxcols     = 5
for i in range(6):
    lay.inputConnectors[i].connect(p.op(f'render_{i}'))
```

Sampling the resulting atlas at the expected tile positions returned
mostly-zero arrays. A screenshot showed the 6 inputs scattered in a 2-col ×
3-row grid (not 5×2), with each tile centered in some weird region. We
verified `align='gridrows'` and `maxcols=5` were both set; the visual
disagreed.

We tried `outputresolution=useinput` (collapsed to 320×240, all 6 tiles
overlapping), `fit=fill` (squashed everything), various `align` enums.
Nothing produced the deterministic 5×2 grid we expected.

After ~30 minutes we gave up and changed the sender to read each
`render_N` TOP directly. The bandwidth is identical (12 × 320×240 = 1 ×
1600×480) and the TOP read time is dominated by the GPU→CPU transfer, not
the per-call overhead. No regressions.

If we ever want a single-call atlas for some reason (e.g., to render the
whole atlas in a single GLSL pass), the right path is probably hand-built:
12 × `transformTOP` + a chained `compositeTOP`/`overTOP` stack. Layout TOP
just isn't worth debugging.

### 6.5 RGB565 byte order

JPEGDEC's `setPixelType` has both `RGB565_LITTLE_ENDIAN` and `RGB565_BIG_
ENDIAN`. The first frame we decoded came out with the colors looking
"plausible but wrong" — reds were dark blue-teal, greens were yellow.

The math: the host CPU is little-endian, so a uint16_t value `0xF800` (pure
red in RGB565) is stored as bytes `{0x00, 0xF8}` in memory. ILI9341 over
SPI, in 16-bit color mode with `dlen_16bit=false`, expects the high byte
first — so it reads bytes `{0x00, 0xF8}` as the value `0x00F8`, which is
RGB565(0, 7, 24) — that dark blue-teal we saw.

Switching JPEGDEC to `RGB565_BIG_ENDIAN` makes it write `0x00F8` for red
into memory — i.e., bytes `{0xF8, 0x00}` — and the panel reads it back as
`0xF800`. Correct.

LovyanGFX *does* have a config option to byte-swap on push (`dlen_16bit =
true`), but our path is "buffer is pre-swapped, push as-is" because that
matches what JPEGDEC outputs.

### 6.6 80 MHz vs 60 MHz SPI

Spec §7 step 1: "Start SPI at 40 MHz; bench 80 MHz on your specific board
before committing." 80 MHz on the S3-FSPI-IOMUX path is a documented
maximum.

We benched 80 MHz with the proper DMA path (`pushImageDMA` + `waitDMA`).
Initial run looked clean. After a few seconds, tearing appeared once every
3–4 seconds — visibly intermittent, hard-to-reproduce-on-demand. Classic
signal-integrity-at-the-edge symptoms. The ES3C28P module's PCB traces
aren't long but aren't impedance-controlled either; 60 MHz had zero visible
issues over many minutes of streaming.

The 60 MHz pure-data transfer time for a 320×240 RGB565 frame is
`(320 × 240 × 16) / 60e6 ≈ 20.5 ms`. Measured wall-clock for `pushImageDMA
+ waitDMA` is ~30 ms — the extra ~10 ms is cmd overhead, DMA setup, and
LGFX's `startWrite/endWrite` bookkeeping. At 80 MHz we'd save ~5 ms; not
worth the reliability cost.

### 6.7 JPEGDEC LDF compatibility

PlatformIO's LDF (Library Dependency Finder) marks JPEGDEC as
"Arduino-only" because its `library.properties` declares `depends=
bb_spi_lcd` (an Arduino-only library it doesn't actually need at runtime).
`lib_compat_mode = off` worked but caused other CMake glue issues.

We vendored JPEGDEC's source files directly into `firmware/lib/JPEGDEC/`:

```
JPEGDEC.h
JPEGDEC.cpp
JPEGDisplay.h, JPEGDisplay.inl
jpeg.inl
my_cm4_simd.h
```

Skipped the S3 SIMD `.S` files because JPEGDEC's SIMD path is gated on
`#ifdef ARDUINO_ARCH_ESP32` — without that macro, the C fallback runs,
which is plenty fast (~30 ms/frame for 320×240 4:4:4 at quality 55).

### 6.8 Sync redundancy → single-send

Spec §4.2 calls for 3× sync packets with 2 ms spacing for fate diversity.
TD's textport flagged our `time.sleep(0.002)` between sends as bad
practice — Python `sleep` on TD's main thread freezes the UI. At 20 fps
the cumulative blocking is `2 × 2ms = 4 ms` per frame, ~8 % of the budget.

Our firmware's "sync past us = present immediately" semantics make sync
loss *almost* free (a missed sync just means we use the next frame's sync
or the 50 ms timeout fallback). So we send once per frame and skip the
multi-send. If multi-device desync ever shows up, the right pattern is
`run('mod("sender")._send_sync(fid)', delayFrames=1)` to schedule the
follow-ups asynchronously.

### 6.9 Drops from `xQueueSend` not counted

Initially, `heartbeat::note_dropped_frame()` was only called when JPEGDEC
returned an error during decode. But the more common drop happens when
`xQueueSend` returns `pdFALSE` because the decode queue is full — a
real-time signal that the UDP RX is producing faster than decode is
consuming. Wiring that into the dropped-frames counter made the heartbeat
table actually informative for tuning.

### 6.10 Provisioning before WiFi

The first iteration started the provisioning console *after*
`wifi_setup::begin()` returned. That works fine when WiFi associates
quickly (<1 s) — but a board that gets rejected from the AP (e.g., MAC
allowlist blocks it) sits in `wifi_setup::begin()` for 30 s, and the
provisioning console isn't running yet, so the host sees timeouts on
`prov`/`get` commands.

Trivial fix — flip the order in `app_main`:

```cpp
provisioning::start();   // start the console first
wifi_setup::begin();     // then attempt association (may block 30 s)
// ...
```

A board that can't connect can now still be re-provisioned to a different
device_id or rotation.

---

## 7. Performance notes

### 7.1 Sustained throughput (per device)

| Stage      | Time    |
|------------|---------|
| JPEGDEC decode (320×240, q=55, 4:4:4)         | ~30 ms |
| `pushImageDMA + waitDMA` @ 60 MHz SPI         | ~30 ms |
| Total serial (decode + push)                  | ~60 ms |
| Sustained framerate                           | **~16 fps** |

### 7.2 Where the 16 fps ceiling comes from

The bottleneck is the serialization. With our single back buffer, decode
and DMA *cannot* overlap — DMA is reading from the same memory decode
needs to write. Two mutually-exclusive paths to push past 16 fps:

- **Two internal-SRAM back buffers** (300 KB total of ~330 KB available
  internal RAM — tight but possible). Decode writes buffer A while DMA
  pushes buffer B; swap on present. New ceiling: `max(decode, push)`
  ≈ 30 ms = 33 fps.

- **Reduce per-frame work.** Lower JPEG quality reduces decode time
  modestly (JPEG decode is dominated by IDCT, not Huffman). Lower SPI
  clock costs DMA time. These don't cleanly add up.

Of these, double-buffering is the one with real headroom. We left it
on the to-do list because the current 16 fps is more than the human eye
needs for the rotating-object effect, and it's much less work than the
mechanical sphere assembly that's still ahead.

### 7.3 Aggregate bandwidth

12 devices × 20 fps × ~8 KB/frame ≈ **1.9 MB/s = 15 Mbps**

That's well within 2.4 GHz 802.11n HT20's practical ~25 Mbps ceiling.
Spec §6.2 calls for dual APs at 16+ devices; we don't need that at 12.

### 7.4 Per-device CPU split

On core 0 the WiFi stack dominates; the UDP RX, sync RX, heartbeat, and
provisioning tasks are essentially idle except during their bursts. On
core 1, the decode task is busy ~50% of the time (30 ms decode every
60 ms frame); the rest is `xQueueReceive` blocking. Plenty of headroom
for diagnostics, calibration tile generation, etc.

---

## 8. File map

```
firmware/
  platformio.ini                  pure espidf, pioarduino platform
  CMakeLists.txt                  trivial project wrapper
  sdkconfig.defaults              PSRAM OPI 80M, Wi-Fi RX buffers, USB-Serial-JTAG console
  partitions.csv                  16 MB single-app + 64 KB NVS
  src/
    main.cpp                      boot, NVS init, task kickoff
    config.h                      wire constants + pulls in secrets.h
    nvs_config.{h,cpp}            NVS namespace "vs", keys "dev_idx" "rot"
    provisioning.{h,cpp}          stdin parser: 'prov N R' / 'get'
    display/
      lgfx_config.h               ILI9341 pin map + 60 MHz SPI
      display_driver.{h,cpp}      back buffer alloc, DMA present, test pattern
      jpeg_decode.{h,cpp}         decode task, sync-aware present
    frame/
      frame_buffer.{h,cpp}        4-slot PSRAM reassembly ring
      sync.{h,cpp}                sync packet listener + task notify
    net/
      protocol.h                  packet struct definitions
      wifi_setup.{h,cpp}          STA, DHCP by default, WIFI_USE_STATIC_IP flag
      udp_receive.{h,cpp}         port 8888 reassembly, drops -> heartbeat counter
      heartbeat.{h,cpp}           1 Hz broadcast on 8890
  lib/JPEGDEC/                    vendored (LDF Arduino-only metadata)
touchdesigner/
  python/
    sender.py                     per-render-TOP read, 4:4:4 encode, IP-by-heartbeat
    heartbeat.py / heartbeat_listener.py  drains 8890, populates hb_table + IP map
    calibration.py / setup_cameras.py / geometry.py  scaffolds (live in /project1)
tools/
  provision_device.py             serial command driver for prov / get
  send_jpeg.py                    standalone single-frame test sender
docs/
  bringup.md, calibration.md, network.md, status.md
  technical_overview.md           (this file)
```

---

## 9. Future work

- **Double internal back buffer** for decode-while-DMA overlap → ~30 fps ceiling
- **Calibration tile via TD-side render** (currently CPU cv2; could be a TD network)
- **80 MHz SPI** — only safely reachable with a board revision with shorter traces
- **Sync redundancy via `run(delayFrames=N)`** if multi-device desync ever appears
- **Adaptive quality** based on aggregate `df/s` from heartbeat — automatic JPEG quality drop when packet drops cross a threshold
- **RSSI in heartbeat** + a TD UI lighting up devices that drop below -75 dBm
- **Static IP build** flip when moving to a fully isolated production AP
- **Spherical assembly + calibration session** — the only thing now blocking
  this from being a sphere instead of 12 boards on a desk
