#include "display/display_driver.h"
#include "display/lgfx_config.h"
#include "config.h"

#include <esp_heap_caps.h>
#include <esp_log.h>
#include <string.h>

static const char* TAG = "display";

namespace display_driver {

static LGFX s_lcd;
static uint16_t* s_back = nullptr;
static volatile uint32_t s_frames_presented = 0;

bool init() {
    if (!s_lcd.init()) {
        return false;
    }
    s_lcd.setRotation(g_cfg.screen_rotation);
    s_lcd.setBrightness(200);
    s_lcd.fillScreen(TFT_BLACK);

    const size_t bytes = (size_t)TILE_W * TILE_H * sizeof(uint16_t);
    s_back = (uint16_t*)heap_caps_malloc(bytes, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    if (!s_back) {
        ESP_LOGE(TAG, "back buffer alloc failed (%u bytes)", (unsigned)bytes);
        return false;
    }
    memset(s_back, 0, bytes);
    ESP_LOGI(TAG, "back buffer: %u bytes internal DMA", (unsigned)bytes);
    return true;
}

// Bypasses JPEGDEC: fills the back buffer with horizontal color bands
// (byte-swapped RGB565 matching what LGFX expects) then pushImageDMA's it.
// If this looks clean and the JPEG path doesn't, the bug is in decode/copy.
void test_back_buffer_bands() {
    if (!s_back) return;
    const uint16_t colors[] = {
        0xFFFF, 0x00F8, 0xE007, 0x1F00,  // W, R, G, B
        0xE0FF, 0xFF07, 0x1FF8, 0x1084,  // Y, C, M, Gray
    };
    const int bands = sizeof(colors) / sizeof(colors[0]);
    const int band_h = TILE_H / bands;
    for (int b = 0; b < bands; ++b) {
        const uint16_t c = colors[b];
        const int y0 = b * band_h;
        const int y1 = (b == bands - 1) ? TILE_H : (b + 1) * band_h;
        for (int y = y0; y < y1; ++y) {
            uint16_t* row = s_back + y * TILE_W;
            for (int x = 0; x < TILE_W; ++x) row[x] = c;
        }
    }
    present();
}

void show_test_pattern() {
    const int32_t w = s_lcd.width();
    const int32_t h = s_lcd.height();
    const uint16_t bars[] = {
        TFT_WHITE, TFT_RED, TFT_GREEN, TFT_BLUE,
        TFT_YELLOW, TFT_CYAN, TFT_MAGENTA, TFT_BLACK,
    };
    const int32_t bar_h = h / (int32_t)(sizeof(bars) / sizeof(bars[0]));
    for (size_t i = 0; i < sizeof(bars) / sizeof(bars[0]); ++i) {
        s_lcd.fillRect(0, (int32_t)i * bar_h, w, bar_h, bars[i]);
    }
    s_lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    s_lcd.setTextDatum(textdatum_t::middle_center);
    s_lcd.setTextSize(6);
    s_lcd.drawNumber(g_cfg.device_index, w / 2, h / 2);

    const int32_t ax = w / 2;
    const int32_t ay = 30;
    s_lcd.fillTriangle(ax, ay - 15, ax - 15, ay + 10, ax + 15, ay + 10, TFT_WHITE);
    s_lcd.fillRect(ax - 4, ay + 10, 8, 20, TFT_WHITE);
}

void present() {
    if (!s_back) return;
    s_lcd.startWrite();
    s_lcd.pushImageDMA(0, 0, TILE_W, TILE_H, s_back);
    s_lcd.endWrite();
    // Wait here rather than at the start of next present — we only have one
    // back buffer, so decode must not begin until DMA is done reading it.
    s_lcd.waitDMA();
    s_frames_presented++;
}

uint32_t frames_presented_count() { return s_frames_presented; }

void sleep() {
    s_lcd.setBrightness(0);  // GPIO45 PWM duty 0 → backlight FET off
    s_lcd.sleep();           // ILI9341 SLPIN
}

uint16_t* back_buffer() { return s_back; }

// All RGB565 values written into the back buffer are byte-swapped relative
// to host (matching what LGFX pushes over the panel SPI without further
// swap).  Helpers below produce values in that on-wire form directly.
static inline uint16_t panel_rgb565(uint8_t r, uint8_t g, uint8_t b) {
    const uint16_t v = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
    return (uint16_t)((v >> 8) | (v << 8));
}

static inline void fill_rect_be(int x, int y, int w, int h, uint16_t color) {
    if (!s_back) return;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > TILE_W) w = TILE_W - x;
    if (y + h > TILE_H) h = TILE_H - y;
    if (w <= 0 || h <= 0) return;
    for (int yy = y; yy < y + h; ++yy) {
        uint16_t* row = s_back + yy * TILE_W + x;
        for (int i = 0; i < w; ++i) row[i] = color;
    }
}

void draw_battery_badge_direct(uint8_t pct) {
    if (pct == 0xFF) return;
    constexpr int W = 22, H = 10, M = 3;
    const int x0 = s_lcd.width() - W - M;
    const int y0 = M;
    uint32_t fill;
    if      (pct >= 50) fill = s_lcd.color888( 40, 220,  80);  // green
    else if (pct >= 20) fill = s_lcd.color888(240, 200,  30);  // yellow
    else                fill = s_lcd.color888(230,  60,  60);  // red
    s_lcd.fillRect(x0,     y0,     W,     H,     TFT_WHITE);
    s_lcd.fillRect(x0 + 1, y0 + 1, W - 2, H - 2, TFT_BLACK);
    int bar_w = ((W - 4) * pct + 50) / 100;
    if (bar_w > 0) s_lcd.fillRect(x0 + 2, y0 + 2, bar_w, H - 4, fill);
    s_lcd.fillRect(x0 + W, y0 + 2, 2, H - 4, TFT_WHITE);
}

void overlay_battery_badge(uint8_t pct) {
    if (pct == 0xFF) return;
    // Badge geometry — top-right corner.
    constexpr int W = 22, H = 10, M = 3;
    const int x0 = TILE_W - W - M;
    const int y0 = M;

    const uint16_t WHITE = panel_rgb565(255, 255, 255);
    const uint16_t BLACK = panel_rgb565(0, 0, 0);
    uint16_t fill;
    if      (pct >= 50) fill = panel_rgb565(40, 220, 80);   // green
    else if (pct >= 20) fill = panel_rgb565(240, 200, 30);  // yellow
    else                fill = panel_rgb565(230, 60, 60);   // red

    // Border + inner blackout, then fill bar.
    fill_rect_be(x0,     y0,     W,     H, WHITE);
    fill_rect_be(x0 + 1, y0 + 1, W - 2, H - 2, BLACK);
    int bar_w = ((W - 4) * pct + 50) / 100;
    if (bar_w > 0) fill_rect_be(x0 + 2, y0 + 2, bar_w, H - 4, fill);

    // Positive terminal nub on the right.
    fill_rect_be(x0 + W, y0 + 2, 2, H - 4, WHITE);
}

void clear_battery_badge_direct() {
    constexpr int W = 22, H = 10, M = 3;
    const int x0 = s_lcd.width() - W - M;
    const int y0 = M;
    // Test pattern's top band is TFT_WHITE — repaint the badge footprint
    // (plus the 2 px terminal nub) with it.
    s_lcd.fillRect(x0, y0, W + 2, H, TFT_WHITE);
}

}  // namespace display_driver
