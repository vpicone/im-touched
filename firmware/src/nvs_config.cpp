#include "nvs_config.h"

#include <esp_log.h>
#include <nvs.h>
#include <nvs_flash.h>

// Namespace + keys for DeviceConfig in NVS.  Spec §5.9 Pattern B.
static const char* NS     = "vs";
static const char* KEY_I  = "dev_idx";
static const char* KEY_R  = "rot";
static const char* TAG    = "nvs_cfg";

DeviceConfig g_cfg;

namespace nvs_config {

bool load(DeviceConfig& out) {
#if !CFG_FROM_NVS
    out.device_index    = DEVICE_INDEX;
    out.screen_rotation = SCREEN_ROTATION;
    return true;
#else
    nvs_handle_t h;
    if (nvs_open(NS, NVS_READONLY, &h) != ESP_OK) {
        ESP_LOGI(TAG, "namespace not provisioned; using defaults");
        return false;
    }
    uint8_t idx = 0, rot = 1;
    esp_err_t e1 = nvs_get_u8(h, KEY_I, &idx);
    esp_err_t e2 = nvs_get_u8(h, KEY_R, &rot);
    nvs_close(h);
    if (e1 != ESP_OK || e2 != ESP_OK) {
        ESP_LOGI(TAG, "keys missing (idx=%s rot=%s); using defaults",
                 esp_err_to_name(e1), esp_err_to_name(e2));
        return false;
    }
    out.device_index    = idx;
    out.screen_rotation = rot;
    ESP_LOGI(TAG, "loaded from NVS: idx=%u rot=%u", idx, rot);
    return true;
#endif
}

bool store(const DeviceConfig& cfg) {
    nvs_handle_t h;
    if (nvs_open(NS, NVS_READWRITE, &h) != ESP_OK) return false;
    bool ok = true;
    if (nvs_set_u8(h, KEY_I, cfg.device_index) != ESP_OK)    ok = false;
    if (nvs_set_u8(h, KEY_R, cfg.screen_rotation) != ESP_OK) ok = false;
    if (nvs_commit(h) != ESP_OK) ok = false;
    nvs_close(h);
    return ok;
}

}  // namespace nvs_config
