#pragma once

// Wire format — spec §4. All packets little-endian.

#include <stdint.h>

// Data packet header, port 8888. Up to CHUNK_SIZE payload follows.
struct __attribute__((packed)) PacketHeader {
    uint16_t frame_id;
    uint8_t  fragment_index;
    uint8_t  fragment_count;   // stored as (count - 1)
    uint16_t frame_size;
    uint8_t  flags;            // bit0 = last fragment
    uint8_t  device_id;        // 0xFF = broadcast
};
static_assert(sizeof(PacketHeader) == 8, "PacketHeader must be 8 bytes");

// Sync packet, broadcast port 8889.
struct __attribute__((packed)) SyncPacket {
    uint8_t  magic;                 // 0xAA
    uint8_t  command;               // 0x01 = display frame
    uint16_t frame_id;
    uint32_t display_deadline_us;
};
static_assert(sizeof(SyncPacket) == 8, "SyncPacket must be 8 bytes");

// Heartbeat packet, ESP32 -> TD, port 8890.
struct __attribute__((packed)) HeartbeatPacket {
    uint8_t  magic;                        // 0xBB
    uint8_t  device_id;
    uint16_t last_frame_id;
    uint32_t uptime_ms;
    uint32_t free_heap;
    uint16_t complete_frames_last_sec;
    uint16_t dropped_frames_last_sec;
};
static_assert(sizeof(HeartbeatPacket) == 16, "HeartbeatPacket must be 16 bytes");

constexpr uint8_t SYNC_MAGIC = 0xAA;
constexpr uint8_t SYNC_CMD_DISPLAY = 0x01;
constexpr uint8_t HB_MAGIC = 0xBB;
constexpr uint8_t FLAG_LAST_FRAGMENT = 0x01;
