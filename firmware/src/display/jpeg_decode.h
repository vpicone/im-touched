#pragma once

// JPEGDEC wrapper — spec §5.4.

#include <stdint.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

namespace jpeg_decode {

struct JpegMsg {
    uint8_t* data;
    uint32_t size;
    uint16_t frame_id;
};

// Start the decode/display task on core 1 (§5.1). Creates the FreeRTOS queue
// and exposes its handle via udp_receive::frame_queue.
// Returns the task handle so sync_ctl can notify on matching sync packets.
TaskHandle_t start();

}  // namespace jpeg_decode
