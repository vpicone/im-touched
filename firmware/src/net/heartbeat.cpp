#include "net/heartbeat.h"
#include "net/protocol.h"

// TODO(spec §4.3 / §5.1): build HeartbeatPacket once per second, send to PC
// (gateway or last-known sender IP). Keep per-second rolling counters.

namespace heartbeat {

void start() {
    // TODO: xTaskCreatePinnedToCore(hb_task, "hb", 4096, nullptr, 2, nullptr, 0);
}

void note_complete_frame() {}
void note_dropped_frame() {}
void note_last_frame_id(uint16_t) {}

}  // namespace heartbeat
