#pragma once

// UDP receive task — spec §5.1 / §5.3.
// Core 0, priority 5. Reads port 8888 (data) and 8889 (sync); enqueues
// complete JPEGs for the decode task.

#include <stdint.h>

namespace udp_receive {

// Start the receive task (must be pinned to core 0).
void start();

// FreeRTOS queue handle for complete JPEG pointers (PSRAM). Consumed by
// display::jpeg_decode. Depth = 2 (§5.1).
extern void* frame_queue;  // QueueHandle_t

}  // namespace udp_receive
