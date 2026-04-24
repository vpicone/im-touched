#include "provisioning.h"
#include "nvs_config.h"
#include "config.h"

#include <stdio.h>
#include <string.h>
#include <esp_log.h>
#include <esp_system.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

static const char* TAG = "prov";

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
            printf("OK: stored idx=%u rot=%u; rebooting\n", idx, rot);
            fflush(stdout);
            vTaskDelay(pdMS_TO_TICKS(100));
            esp_restart();
        } else if (strcmp(line, "get") == 0) {
            printf("OK: idx=%u rot=%u\n", g_cfg.device_index, g_cfg.screen_rotation);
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
