#include "frame/sync.h"
#include "net/protocol.h"
#include "display/display_driver.h"
#include "config.h"

#include <errno.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <lwip/sockets.h>

static const char* TAG = "sync";

namespace sync_ctl {

static volatile uint16_t s_last_frame_id = 0xFFFE;
static volatile bool     s_sync_ever     = false;
static TaskHandle_t      s_decode_task   = nullptr;

static void sync_task(void*) {
    int sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (sock < 0) {
        ESP_LOGE(TAG, "socket errno=%d", errno);
        vTaskDelete(nullptr);
        return;
    }
    int enable = 1;
    setsockopt(sock, SOL_SOCKET, SO_BROADCAST, &enable, sizeof(enable));

    sockaddr_in addr = {};
    addr.sin_family      = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port        = htons(UDP_SYNC_PORT);
    if (bind(sock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        ESP_LOGE(TAG, "bind errno=%d", errno);
        close(sock);
        vTaskDelete(nullptr);
        return;
    }
    ESP_LOGI(TAG, "listening on udp/%u", UDP_SYNC_PORT);

    SyncPacket pkt;
    for (;;) {
        int n = recvfrom(sock, &pkt, sizeof(pkt), 0, nullptr, nullptr);
        if (n < (int)sizeof(SyncPacket)) continue;
        if (pkt.magic != SYNC_MAGIC || pkt.command != SYNC_CMD_DISPLAY) continue;

        s_last_frame_id = pkt.frame_id;
        s_sync_ever = true;
        if (s_decode_task) xTaskNotifyGive(s_decode_task);
    }
}

void start(TaskHandle_t decode_task) {
    s_decode_task = decode_task;
    xTaskCreatePinnedToCore(sync_task, "sync", 4096, nullptr, 5, nullptr, 0);
}

void wait_and_present(uint16_t frame_id) {
    // Until we've ever seen a sync packet, don't wait — this keeps single-
    // device bring-up at full speed.
    if (!s_sync_ever) {
        display_driver::present();
        return;
    }

    // Signed 16-bit delta handles frame_id wraparound.  If sync is already at
    // or past us, present immediately — waiting for a sync that already
    // happened would just add latency and push decode into buffer-overrun.
    const int16_t diff = (int16_t)(s_last_frame_id - frame_id);
    if (diff >= 0) {
        display_driver::present();
        return;
    }

    // Sync hasn't caught up yet — wait briefly.
    const int64_t deadline_us = esp_timer_get_time() + 50 * 1000;
    for (;;) {
        const int64_t remaining_us = deadline_us - esp_timer_get_time();
        if (remaining_us <= 0) break;
        const uint32_t wait_ticks = pdMS_TO_TICKS((remaining_us + 999) / 1000);
        ulTaskNotifyTake(pdTRUE, wait_ticks ? wait_ticks : 1);
        const int16_t d = (int16_t)(s_last_frame_id - frame_id);
        if (d >= 0) break;
    }
    display_driver::present();
}

}  // namespace sync_ctl
