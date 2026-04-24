#include "frame/frame_buffer.h"
#include "config.h"

#include <esp_heap_caps.h>
#include <esp_log.h>

static const char* TAG = "fb";

namespace frame_buffer {

static uint8_t* s_buf[NUM_SLOTS] = {};
static volatile uint8_t s_fill_idx = 0;

bool init() {
    for (int i = 0; i < NUM_SLOTS; ++i) {
        s_buf[i] = (uint8_t*)heap_caps_malloc(MAX_FRAME_SIZE, MALLOC_CAP_SPIRAM);
        if (!s_buf[i]) {
            ESP_LOGE(TAG, "PSRAM alloc failed for slot %d", i);
            return false;
        }
    }
    ESP_LOGI(TAG, "reassembly: %d slots x %u bytes PSRAM",
             NUM_SLOTS, (unsigned)MAX_FRAME_SIZE);
    return true;
}

uint8_t* fill_buffer() { return s_buf[s_fill_idx]; }

uint8_t* flip() {
    uint8_t* prev = s_buf[s_fill_idx];
    s_fill_idx = (s_fill_idx + 1) % NUM_SLOTS;
    return prev;
}

}  // namespace frame_buffer
