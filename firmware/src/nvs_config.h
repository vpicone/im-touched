#pragma once

// NVS-backed device config. Spec §5.9 Pattern B.
// Provisioning tool: tools/provision_device.py

#include "config.h"

namespace nvs_config {

// Read DeviceConfig from NVS. If Pattern A (-DCFG_FROM_NVS=0), returns the
// compile-time DEVICE_INDEX / SCREEN_ROTATION instead.
bool load(DeviceConfig& out);

// Write config to NVS. Used by provisioning path.
bool store(const DeviceConfig& cfg);

}  // namespace nvs_config
