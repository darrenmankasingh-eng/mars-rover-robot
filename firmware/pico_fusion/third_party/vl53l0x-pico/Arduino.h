#ifndef VL53L0X_PICO_ARDUINO_H
#define VL53L0X_PICO_ARDUINO_H

#include <stdint.h>
#include <stddef.h>
#include "pico/stdlib.h"

using boolean = bool;

static inline uint32_t millis()
{
    return to_ms_since_boot(get_absolute_time());
}

#endif
