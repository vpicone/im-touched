#include "display/jpeg_decode.h"
#include "display/display_driver.h"
#include "frame/sync.h"
#include "net/udp_receive.h"
#include "net/heartbeat.h"
#include "battery.h"
#include "config.h"

#include <JPEGDEC.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>
#include <string.h>

static const char* TAG = "jpeg";

static JPEGDEC       s_jpeg;
static QueueHandle_t s_queue  = nullptr;
static TaskHandle_t  s_task   = nullptr;

static int jpeg_draw(JPEGDRAW* d) {
    uint16_t* dst_base = display_driver::back_buffer();
    if (!dst_base) return 0;
    const int stride = TILE_W;
    for (int y = 0; y < d->iHeight; ++y) {
        const int dy = d->y + y;
        if (dy < 0 || dy >= TILE_H) continue;
        uint16_t* dst = dst_base + dy * stride + d->x;
        uint16_t* src = d->pPixels + y * d->iWidth;
        int w = d->iWidthUsed;
        if (d->x + w > TILE_W) w = TILE_W - d->x;
        if (w > 0) memcpy(dst, src, w * sizeof(uint16_t));
    }
    return 1;
}

static void decode_task(void*) {
    for (;;) {
        jpeg_decode::JpegMsg msg;
        if (xQueueReceive(s_queue, &msg, portMAX_DELAY) != pdTRUE) continue;

        if (!s_jpeg.openRAM(msg.data, msg.size, jpeg_draw)) {
            ESP_LOGW(TAG, "openRAM failed (size=%lu)", (unsigned long)msg.size);
            heartbeat::note_dropped_frame();
            continue;
        }
        s_jpeg.setPixelType(RGB565_BIG_ENDIAN);

        const int64_t t0 = esp_timer_get_time();
        const int ok = s_jpeg.decode(0, 0, 0);
        const int64_t t1 = esp_timer_get_time();
        s_jpeg.close();

        if (!ok) {
            ESP_LOGW(TAG, "decode failed");
            heartbeat::note_dropped_frame();
            continue;
        }

        const int64_t t2 = esp_timer_get_time();
        // Draw the battery badge into the back buffer only while on USB —
        // during normal sphere operation (battery only) the screen stays clean.
        if (battery::on_external_power()) {
            display_driver::overlay_battery_badge(battery::percent());
        }

        sync_ctl::wait_and_present(msg.frame_id);
        const int64_t t3 = esp_timer_get_time();

        heartbeat::note_complete_frame();
        heartbeat::note_last_frame_id(msg.frame_id);

        static int64_t last_log = 0;
        if (t1 - last_log > 2000000) {  // every 2s
            ESP_LOGI(TAG, "decode=%lld us, present=%lld us, size=%lu B",
                     (long long)(t1 - t0), (long long)(t3 - t2),
                     (unsigned long)msg.size);
            last_log = t1;
        }
    }
}

namespace jpeg_decode {

TaskHandle_t start() {
    s_queue = xQueueCreate(2, sizeof(JpegMsg));
    udp_receive::frame_queue = (void*)s_queue;
    xTaskCreatePinnedToCore(decode_task, "jpeg", 8192, nullptr, 5, &s_task, 1);
    return s_task;
}

}  // namespace jpeg_decode
