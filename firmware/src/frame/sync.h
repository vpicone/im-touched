#pragma once

// Buffer-swap / sync policy — spec §5.6.

#include <stdint.h>

namespace sync_ctl {

// Called from UDP RX task when a sync packet arrives.
// - magic != 0xAA or command != 0x01 -> ignore.
// - frame_id matches completed back buffer -> swap (honor deadline if usable).
// - No valid back buffer -> keep previous frame.
void on_sync_packet(uint16_t frame_id, uint32_t display_deadline_us);

// Implicit fallback: called from a low-rate timer. Back-buffer frame
// complete >50 ms with no matching broadcast -> swap anyway.
void service_fallback();

}  // namespace sync_ctl
