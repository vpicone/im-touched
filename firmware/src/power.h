#pragma once

// Power control: BOOT-button (IO0) long-press → ESP32-S3 deep sleep.
// While asleep, the on-board charging IC keeps charging the battery via
// USB-C with the ESP32 drawing only RTC current (~10 µA).

namespace power {

// Log the wakeup cause early in boot. Cheap; safe to call before display
// init.
void log_wake_cause();

// Configure IO0 as input-with-pullup and spawn the watcher task. Long-
// pressing BOOT for ~2 s triggers `enter_deep_sleep()`. Wake on next
// BOOT press (ext0, level low). Call after display init — the sleep
// path turns the backlight off via display_driver.
void start();

}  // namespace power
