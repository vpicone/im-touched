#pragma once

// Battery monitor — periodic ADC sampling on GPIO9 (datasheet §4.2).
// A sustained reading above ~4.15 V is treated as "external power present"
// (USB plugged in / charging), since unloaded LiPo tops out around 4.20 V
// and falls quickly once disconnected.

#include <stdint.h>

namespace battery {

void start();

// Latest estimated battery voltage in millivolts.
uint32_t voltage_mv();

// State-of-charge estimate, 0..100, from a simple LiPo discharge curve.
uint8_t percent();

// True if recent samples suggest USB / external power.
bool on_external_power();

}  // namespace battery
