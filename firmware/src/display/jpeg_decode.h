#pragma once

// JPEGDEC wrapper — spec §5.4.

#include <stdint.h>

namespace jpeg_decode {

// Queue message: one complete JPEG ready to decode.
struct JpegMsg {
    uint8_t* data;
    uint32_t size;
};

// Start the decode/display task on core 1 (§5.1). Creates the FreeRTOS queue
// and exposes its handle via udp_receive::frame_queue.
void start();

}  // namespace jpeg_decode
