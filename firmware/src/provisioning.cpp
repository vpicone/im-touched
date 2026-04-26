#include "provisioning.h"
#include "nvs_config.h"
#include "config.h"

#include <stdio.h>
#include <string.h>
#include <esp_log.h>
#include <esp_mac.h>
#include <esp_system.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

static const char* TAG = "prov";

static void format_mac(char* out) {
    uint8_t mac[6] = {0};
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    snprintf(out, 18, "%02X:%02X:%02X:%02X:%02X:%02X",
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
}

static void prov_task(void*) {
    ESP_LOGI(TAG, "console ready; commands: 'prov <idx> <rot>' | 'get'");
    char line[64];
    for (;;) {
        if (!fgets(line, sizeof(line), stdin)) {
            vTaskDelay(pdMS_TO_TICKS(50));
            continue;
        }
        // Strip trailing newline.
        size_t n = strlen(line);
        while (n > 0 && (line[n - 1] == '\n' || line[n - 1] == '\r')) line[--n] = 0;
        if (n == 0) continue;

        unsigned idx, rot;
        if (sscanf(line, "prov %u %u", &idx, &rot) == 2) {
            if (idx > 254 || rot > 3) {
                printf("ERR: idx<=254 rot<=3\n");
                continue;
            }
            DeviceConfig cfg = { (uint8_t)idx, (uint8_t)rot };
            if (!nvs_config::store(cfg)) {
                printf("ERR: nvs_store failed\n");
                continue;
            }
            char mac[18];
            format_mac(mac);
            printf("OK: stored idx=%u rot=%u mac=%s; rebooting\n", idx, rot, mac);
            fflush(stdout);
            vTaskDelay(pdMS_TO_TICKS(100));
            esp_restart();
        } else if (strcmp(line, "get") == 0) {
            char mac[18];
            format_mac(mac);
            printf("OK: idx=%u rot=%u mac=%s\n",
                   g_cfg.device_index, g_cfg.screen_rotation, mac);
            fflush(stdout);
        } else {
            printf("ERR: unknown command '%s'\n", line);
            fflush(stdout);
        }
    }
}

namespace provisioning {

void start() {
    xTaskCreatePinnedToCore(prov_task, "prov", 4096, nullptr, 1, nullptr, 0);
}

}  // namespace provisioning
