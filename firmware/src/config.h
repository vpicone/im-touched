#pragma once

// Device / network configuration. Values come from either compile-time flags
// (Pattern A, spec §5.9) or NVS at boot (Pattern B).

#include <stdint.h>

#ifndef CFG_FROM_NVS
#define CFG_FROM_NVS 1
#endif

// Network — §3 / §6.1
#define UDP_DATA_PORT   8888
#define UDP_SYNC_PORT   8889
#define UDP_HB_PORT     8890

#define WIFI_SSID       "video-sphere"
#define WIFI_PASSWORD   ""

#if __has_include("secrets.h")
#include "secrets.h"
#endif

#define IP_GATEWAY_D    1
#define IP_DEVICE_BASE  101   // devices at .101 .. .(100+N)

// Frame geometry — §2.1 / §4.1. Landscape orientation (320 wide x 240 tall);
// LGFX setRotation(1) rotates the native 240x320 panel 90° CW.
#define TILE_W          320
#define TILE_H          240
#define MAX_FRAME_SIZE  32768
#define CHUNK_SIZE      1024
#define MAX_FRAGMENTS   32

struct DeviceConfig {
    uint8_t device_index;     // 0..N-1
    uint8_t screen_rotation;  // 0..3, LovyanGFX convention
};

// Populated by load_device_config() on boot.
extern DeviceConfig g_cfg;
