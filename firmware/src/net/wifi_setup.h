#pragma once

// WiFi bring-up — spec §5.7.
// WiFi.config() MUST precede WiFi.begin(). Static IP = 192.168.4.(100 + idx).

namespace wifi_setup {

// Bring up STA with static IP derived from g_cfg.device_index.
// Call once in setup(). Blocks until connected or times out.
void begin();

// Call from main loop or a watchdog task. Reconnects without reboot if no
// valid frame received in 3 s (§5.7).
void service();

}  // namespace wifi_setup
