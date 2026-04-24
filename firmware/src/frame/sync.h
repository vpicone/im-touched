#pragma once

// Buffer-swap / sync policy — spec §5.6.
// PC broadcasts SyncPacket(frame_id) on port 8889; devices with that frame
// ready swap together.  Decoder waits up to 50 ms post-decode for a matching
// sync; after that, falls back to swap-anyway (§5.6 last bullet).

#include <stdint.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

namespace sync_ctl {

// Start the UDP sync listener task on core 0.  decode_task is notified when
// a matching frame_id arrives so it can unblock and call present().
void start(TaskHandle_t decode_task);

// Called by the decode task after decoding `frame_id` into the back buffer.
// Blocks until matching sync received OR 50 ms elapse, then presents.
// If no sync packet has ever been seen, presents immediately (single-device
// bring-up).
void wait_and_present(uint16_t frame_id);

}  // namespace sync_ctl
