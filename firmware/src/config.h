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

// LAN config — there are two "touch-me" APs in range with different subnets;
// we lock onto the right one by BSSID + static IP to eliminate any roaming.
#define IP_SUBNET_PREFIX "192.168.8."        // 24-bit prefix, "X.Y.Z."
#define IP_GATEWAY       "192.168.8.1"
#define IP_NETMASK       "255.255.255.0"
#define IP_DEVICE_BASE   101                 // device IPs: 192.168.8.(101 + idx)

// BSSID of the GL.iNet AP serving our 192.168.8.0/24 LAN — stable now that
// "Enable Randomized BSSID" is disabled in the router's WiFi settings.
// Anything else broadcasting "touch-me" is the home network — ignore it.
#define WIFI_LOCK_BSSID  { 0x94, 0x83, 0xc4, 0x7d, 0xa4, 0x3d }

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
