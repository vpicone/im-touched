#include "nvs_config.h"

// TODO(spec §5.9): implement with nvs_flash / Preferences.
//   - Namespace: "vs"
//   - Keys: "dev_idx" (u8), "rotation" (u8)
//   - If CFG_FROM_NVS==0, return compile-time values without touching NVS.

DeviceConfig g_cfg;

namespace nvs_config {

bool load(DeviceConfig& out) {
    (void)out;
    return false;  // TODO
}

bool store(const DeviceConfig& cfg) {
    (void)cfg;
    return false;  // TODO
}

}  // namespace nvs_config
