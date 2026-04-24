#include "net/heartbeat.h"
#include "net/protocol.h"
#include "config.h"

#include <esp_log.h>
#include <esp_timer.h>
#include <esp_heap_caps.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <lwip/sockets.h>
#include <atomic>

static const char* TAG = "hb";

static std::atomic<uint16_t> s_complete_count{0};
static std::atomic<uint16_t> s_dropped_count{0};
static std::atomic<uint16_t> s_last_frame_id{0};

static void hb_task(void*) {
    int sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    int enable = 1;
    setsockopt(sock, SOL_SOCKET, SO_BROADCAST, &enable, sizeof(enable));

    sockaddr_in dst = {};
    dst.sin_family = AF_INET;
    dst.sin_addr.s_addr = htonl(INADDR_BROADCAST);  // 255.255.255.255
    dst.sin_port = htons(UDP_HB_PORT);

    ESP_LOGI(TAG, "sending to broadcast:%u every 1s", UDP_HB_PORT);

    for (;;) {
        HeartbeatPacket p = {};
        p.magic     = HB_MAGIC;
        p.device_id = g_cfg.device_index;
        p.last_frame_id           = s_last_frame_id.load();
        p.uptime_ms               = (uint32_t)(esp_timer_get_time() / 1000);
        p.free_heap               = (uint32_t)esp_get_free_heap_size();
        p.complete_frames_last_sec = s_complete_count.exchange(0);
        p.dropped_frames_last_sec  = s_dropped_count.exchange(0);

        sendto(sock, &p, sizeof(p), 0,
               reinterpret_cast<sockaddr*>(&dst), sizeof(dst));
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

namespace heartbeat {

void start() {
    xTaskCreatePinnedToCore(hb_task, "hb", 4096, nullptr, 2, nullptr, 0);
}

void note_complete_frame()              { s_complete_count.fetch_add(1); }
void note_dropped_frame()                { s_dropped_count.fetch_add(1);  }
void note_last_frame_id(uint16_t id)     { s_last_frame_id.store(id);     }

}  // namespace heartbeat
