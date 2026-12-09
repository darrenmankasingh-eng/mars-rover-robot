#ifndef MARS_ROVER_VL53L0X_H
#define MARS_ROVER_VL53L0X_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    VL53L0X_NOT_READY = 0,
    VL53L0X_VALID,
    VL53L0X_INVALID,
    VL53L0X_IO_ERROR,
    VL53L0X_NOT_INITIALIZED
} vl53l0x_result_t;

typedef struct {
    uint16_t distance_mm;
    uint8_t range_status;
} vl53l0x_reading_t;

bool vl53l0x_init(void);

vl53l0x_result_t vl53l0x_poll(
    vl53l0x_reading_t *reading
);

#ifdef __cplusplus
}
#endif

#endif
