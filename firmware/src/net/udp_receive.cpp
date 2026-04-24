#include "net/udp_receive.h"
#include "net/protocol.h"
#include "net/heartbeat.h"
#include "frame/frame_buffer.h"
#include "display/jpeg_decode.h"
#include "config.h"

#include <string.h>
#include <errno.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>
#include <lwip/sockets.h>

// Spec §5.3. Parse PacketHeader, track received_mask, discard duplicates and
// stale frames (>100 ms), enqueue complete JPEGs for the decode task.

static const char* TAG = "udp";

static void rx_task(void*) {
    int sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (sock < 0) {
        ESP_LOGE(TAG, "socket() errno=%d", errno);
        vTaskDelete(nullptr);
        return;
    }
    int rcvbuf = 64 * 1024;
    setsockopt(sock, SOL_SOCKET, SO_RCVBUF, &rcvbuf, sizeof(rcvbuf));

    sockaddr_in addr = {};
    addr.sin_family      = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port        = htons(UDP_DATA_PORT);
    if (bind(sock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        ESP_LOGE(TAG, "bind errno=%d", errno);
        close(sock);
        vTaskDelete(nullptr);
        return;
    }
    ESP_LOGI(TAG, "listening on udp/%u", UDP_DATA_PORT);

    uint8_t    pkt[CHUNK_SIZE + sizeof(PacketHeader) + 16];

    uint16_t   cur_id       = 0xFFFF;
    uint32_t   cur_mask     = 0;
    uint8_t    cur_expected = 0;
    uint8_t    cur_received = 0;
    uint16_t   cur_size     = 0;
    int64_t    cur_start_us = 0;
    bool       cur_live     = false;

    for (;;) {
        int n = recvfrom(sock, pkt, sizeof(pkt), 0, nullptr, nullptr);
        if (n < 0) { ESP_LOGW(TAG, "recvfrom errno=%d", errno); continue; }
        if (n < (int)sizeof(PacketHeader)) continue;

        auto* h = reinterpret_cast<PacketHeader*>(pkt);
        if (h->device_id != g_cfg.device_index && h->device_id != 0xFF) continue;
        if (h->frame_size == 0 || h->frame_size > MAX_FRAME_SIZE) continue;
        const uint8_t expected = (uint8_t)(h->fragment_count + 1);
        if (expected == 0 || expected > MAX_FRAGMENTS) continue;
        if (h->fragment_index >= expected) continue;

        const int64_t now_us = esp_timer_get_time();

        // New frame (or previous one went stale).
        const bool stale = cur_live && (now_us - cur_start_us) > 100000;
        if (!cur_live || h->frame_id != cur_id || stale) {
            cur_id       = h->frame_id;
            cur_mask     = 0;
            cur_received = 0;
            cur_expected = expected;
            cur_size     = h->frame_size;
            cur_start_us = now_us;
            cur_live     = true;
        }

        const uint32_t bit = 1UL << h->fragment_index;
        if (cur_mask & bit) continue;  // duplicate

        const uint8_t*  payload = pkt + sizeof(PacketHeader);
        const int       plen    = n - (int)sizeof(PacketHeader);
        const uint32_t  offset  = (uint32_t)h->fragment_index * CHUNK_SIZE;
        if (offset + plen > cur_size) continue;
        memcpy(frame_buffer::fill_buffer() + offset, payload, plen);

        cur_mask |= bit;
        cur_received++;

        if (cur_received == cur_expected) {
            // Hand the filled buffer to the decoder and flip to the other slot
            // so subsequent fragments don't clobber in-flight decode.
            uint8_t* finished = frame_buffer::flip();
            jpeg_decode::JpegMsg msg = { finished, cur_size, cur_id };
            if (udp_receive::frame_queue) {
                if (xQueueSend(static_cast<QueueHandle_t>(udp_receive::frame_queue),
                               &msg, 0) != pdTRUE) {
                    heartbeat::note_dropped_frame();  // decoder can't keep up
                }
            }
            cur_live = false;
        }
    }
}

namespace udp_receive {

void* frame_queue = nullptr;

void start() {
    xTaskCreatePinnedToCore(rx_task, "udp_rx", 4096, nullptr, 5, nullptr, 0);
}

}  // namespace udp_receive
