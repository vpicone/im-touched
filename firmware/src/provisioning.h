#pragma once

// Minimal serial-console provisioning task.  Reads lines from stdin and
// accepts these commands:
//   prov <idx> <rot>   — store DeviceConfig and reboot
//   get                — print current device_index / rotation
// Lives on core 0, priority 1.  Used by tools/provision_device.py.

namespace provisioning {

void start();

}  // namespace provisioning
