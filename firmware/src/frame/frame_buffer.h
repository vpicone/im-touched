#pragma once

// N-slot frame reassembly — spec §5.2 / §5.3.
//
// RX writes into fill_buffer(); on complete it calls flip() which advances
// to the next slot and returns the pointer that was being filled.  With 4
// slots we can have (1 filling) + (up to 2 queued for decode) + (1 decoding)
// simultaneously without RX overrunning the slot the decoder is still reading.

#include <stdint.h>

namespace frame_buffer {

constexpr int NUM_SLOTS = 4;

bool init();

uint8_t* fill_buffer();  // the slot UDP RX is currently filling
uint8_t* flip();         // advance to next slot; returns the just-filled buffer

}  // namespace frame_buffer
