#pragma once

#include <stdint.h>

// Heartbeat task — spec §4.3 / §5.1. 1 Hz, priority 2, core 0.
// Sends HeartbeatPacket to PC on port 8890.

namespace heartbeat {

void start();

// Called from frame reassembly + decode paths to maintain counters.
void note_complete_frame();
void note_dropped_frame();
void note_last_frame_id(uint16_t id);

}  // namespace heartbeat
