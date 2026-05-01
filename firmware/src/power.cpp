#include "power.h"
#include "display/display_driver.h"

#include <driver/gpio.h>
#include <esp_log.h>
#include <esp_sleep.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

static const char* TAG = "power";

namespace power {

constexpr gpio_num_t kBootButton  = GPIO_NUM_0;
constexpr uint32_t   kLongPressMs = 2000;
constexpr uint32_t   kPollMs      = 50;

void log_wake_cause() {
    switch (esp_sleep_get_wakeup_cause()) {
        case ESP_SLEEP_WAKEUP_EXT0:
            ESP_LOGI(TAG, "wake from deep sleep (BOOT button)");
            break;
        case ESP_SLEEP_WAKEUP_UNDEFINED:
            ESP_LOGI(TAG, "cold boot");
            break;
        default:
            ESP_LOGI(TAG, "wake cause: %d", (int)esp_sleep_get_wakeup_cause());
            break;
    }
}

static void enter_deep_sleep() {
    ESP_LOGI(TAG, "long-press detected, entering deep sleep");

    // Backlight off — dominant load (~79 mA).
    display_driver::sleep();

    // Wait for release: ext0 wakes on level=0, so if BOOT is still held
    // when we enter sleep, we'd wake immediately.
    while (gpio_get_level(kBootButton) == 0) {
        vTaskDelay(pdMS_TO_TICKS(20));
    }
    vTaskDelay(pdMS_TO_TICKS(50));  // settle

    ESP_ERROR_CHECK(esp_sleep_enable_ext0_wakeup(kBootButton, 0));
    esp_deep_sleep_start();  // does not return
}

static void task(void*) {
    uint32_t held_ms = 0;
    while (true) {
        if (gpio_get_level(kBootButton) == 0) {
            held_ms += kPollMs;
            if (held_ms >= kLongPressMs) {
                enter_deep_sleep();
            }
        } else {
            held_ms = 0;
        }
        vTaskDelay(pdMS_TO_TICKS(kPollMs));
    }
}

void start() {
    gpio_config_t cfg = {
        .pin_bit_mask = 1ULL << kBootButton,
        .mode         = GPIO_MODE_INPUT,
        .pull_up_en   = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type    = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&cfg));

    xTaskCreatePinnedToCore(task, "power", 3072, nullptr, 4, nullptr, 1);
    ESP_LOGI(TAG, "BOOT watcher up: hold %u ms to sleep", (unsigned)kLongPressMs);
}

}  // namespace power
