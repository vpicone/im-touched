#include <esp_log.h>
#include <esp_psram.h>
#include <nvs_flash.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "config.h"
#include "nvs_config.h"
#include "power.h"
#include "display/display_driver.h"
#include "display/jpeg_decode.h"
#include "frame/frame_buffer.h"
#include "frame/sync.h"
#include "net/wifi_setup.h"
#include "net/udp_receive.h"
#include "net/heartbeat.h"
#include "provisioning.h"
#include "battery.h"

static const char* TAG = "video-sphere";

extern "C" void app_main(void) {
    esp_err_t nvs_ret = nvs_flash_init();
    if (nvs_ret == ESP_ERR_NVS_NO_FREE_PAGES || nvs_ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ESP_ERROR_CHECK(nvs_flash_init());
    }

    ESP_LOGI(TAG, "boot. psram=%u bytes", (unsigned)esp_psram_get_size());
    power::log_wake_cause();

#if CFG_FROM_NVS
    if (!nvs_config::load(g_cfg)) {
        g_cfg.device_index = 0;
        g_cfg.screen_rotation = 1;
    }
#else
    g_cfg.device_index = DEVICE_INDEX;
    g_cfg.screen_rotation = SCREEN_ROTATION;
#endif
    ESP_LOGI(TAG, "device_index=%u rotation=%u", g_cfg.device_index, g_cfg.screen_rotation);

    if (!display_driver::init()) { ESP_LOGE(TAG, "display init failed"); return; }
    if (!frame_buffer::init())   { ESP_LOGE(TAG, "frame buffer init failed"); return; }
    display_driver::show_test_pattern();

    // Battery sampling runs during WiFi connect; ~2 s later the deferred
    // task below will paint the badge onto the test pattern if we're on USB.
    battery::start();

    // Periodic test-pattern badge refresh: only paints while no JPEG frames
    // have been presented yet, so once TD takes over the JPEG-overlay path
    // takes responsibility and this task exits.
    xTaskCreatePinnedToCore([](void*) {
        vTaskDelay(pdMS_TO_TICKS(2000));   // let ADC running-avg settle
        bool last_shown = false;
        while (display_driver::frames_presented_count() == 0) {
            const bool now_on = battery::on_external_power();
            if (now_on) {
                display_driver::draw_battery_badge_direct(battery::percent());
                last_shown = true;
            } else if (last_shown) {
                display_driver::clear_battery_badge_direct();
                last_shown = false;
            }
            vTaskDelay(pdMS_TO_TICKS(1000));
        }
        vTaskDelete(nullptr);
    }, "batt_init_draw", 2048, nullptr, 1, nullptr, 0);

    // BOOT-button watcher: long-press → deep sleep so USB-C can charge
    // the battery without the device drawing 150+ mA.
    power::start();

    // Start the provisioning console FIRST so a misprovisioned device can be
    // re-provisioned even if WiFi never connects.
    provisioning::start();

    wifi_setup::begin();

    TaskHandle_t decode_task = jpeg_decode::start();
    sync_ctl::start(decode_task);
    udp_receive::start();
    heartbeat::start();

    while (true) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
