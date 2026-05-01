#pragma once

// Display driver — spec §5.4.

#include <stdint.h>

namespace display_driver {

// Initialize LGFX, allocate the RGB565 back buffer in internal SRAM
// (MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL, spec §5.2), apply rotation.
bool init();

// Bring-up smoke test: color bars + device index + up-arrow.
void show_test_pattern();

// Diagnostic: fill back buffer with bands and DMA-push. Isolates decode vs display.
void test_back_buffer_bands();

// DMA push the back buffer to the panel.
void present();

// Backlight off + panel sleep, called from power::enter_deep_sleep before
// the chip-wide deep sleep. Backlight is the dominant load (~79 mA).
void sleep();

// Raw RGB565 back buffer (TILE_W * TILE_H * 2 bytes).
uint16_t* back_buffer();

}  // namespace display_driver
