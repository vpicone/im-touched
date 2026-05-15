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

// Tiny "USB plugged in / charging" badge in the top-right corner of the
// back buffer.  No-op if pct == 0xFF (sentinel for "don't draw").  Caller
// passes battery percent 0..100; the bar colour reflects level.
void overlay_battery_badge(uint8_t pct);

// Same badge, painted directly on the panel via LGFX primitives — used while
// the test pattern is showing (which is drawn LGFX-direct, not via the back
// buffer, so overlay_battery_badge wouldn't reach it).
void draw_battery_badge_direct(uint8_t pct);

// Overwrite the badge area with the test pattern's top-band colour (white),
// erasing whatever was last drawn.  Use when external power drops while the
// test pattern is still visible.
void clear_battery_badge_direct();

// Number of times present() has been called.  Lets bring-up code tell whether
// the test pattern is still visible (count == 0) or has been overdrawn.
uint32_t frames_presented_count();

// DMA push the back buffer to the panel.
void present();

// Backlight off + panel sleep, called from power::enter_deep_sleep before
// the chip-wide deep sleep. Backlight is the dominant load (~79 mA).
void sleep();

// Raw RGB565 back buffer (TILE_W * TILE_H * 2 bytes).
uint16_t* back_buffer();

}  // namespace display_driver
