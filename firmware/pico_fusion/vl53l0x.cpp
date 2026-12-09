#include "vl53l0x.h"
#include "science_i2c.h"
#include "third_party/vl53l0x-pico/VL53L0X.h"
#include "third_party/vl53l0x-pico/Wire.h"

#include <stdio.h>
#include "hardware/gpio.h"
#include "hardware/i2c.h"
#include "pico/stdlib.h"

#define VL53L0X_TIMEOUT_MS 500
#define VL53L0X_PERIOD_MS 100

#define VL53L0X_MIN_MM 30
#define VL53L0X_MAX_MM 1200

static VL53L0X sensor;
static bool initialized = false;

extern "C" bool vl53l0x_init(void)
{
    initialized = false;

    science_i2c_init();

    sensor.setBus(&Wire);
    sensor.setTimeout(VL53L0X_TIMEOUT_MS);

    Wire.clearError();

    uint8_t model_id = sensor.readReg(0xC0);

    if (Wire.hasError() || model_id != 0xEE)
    {
        printf(
            "VL53L0X not found; model ID 0x%02X\n",
            model_id
        );

        return false;
    }

    if (!sensor.init() || Wire.hasError())
    {
        printf("VL53L0X initialization failed\n");
        return false;
    }

    sensor.startContinuous(VL53L0X_PERIOD_MS);

    if (Wire.hasError())
    {
        printf("VL53L0X ranging start failed\n");
        return false;
    }

    initialized = true;

    printf("VL53L0X initialized on I2C1\n");

    return true;
}

extern "C" vl53l0x_result_t vl53l0x_poll(
    vl53l0x_reading_t *reading)
{
    if (reading == nullptr)
    {
        return VL53L0X_INVALID;
    }

    reading->distance_mm = 0;
    reading->range_status = 0xFF;

    if (!initialized)
    {
        return VL53L0X_NOT_INITIALIZED;
    }

    Wire.clearError();

    uint8_t interrupt_status =
        sensor.readReg(
            VL53L0X::RESULT_INTERRUPT_STATUS
        );

    if (Wire.hasError())
    {
        return VL53L0X_IO_ERROR;
    }

    if ((interrupt_status & 0x07) == 0)
    {
        return VL53L0X_NOT_READY;
    }

    uint8_t data[12] = {};

    sensor.readMulti(
        VL53L0X::RESULT_RANGE_STATUS,
        data,
        sizeof(data)
    );

    if (Wire.hasError())
    {
        return VL53L0X_IO_ERROR;
    }

    sensor.writeReg(
        VL53L0X::SYSTEM_INTERRUPT_CLEAR,
        0x01
    );

    if (Wire.hasError())
    {
        return VL53L0X_IO_ERROR;
    }

    reading->range_status =
        (data[0] >> 3) & 0x0F;

    reading->distance_mm =
        ((uint16_t)data[10] << 8) |
        data[11];

    // Conservative raw device status filter.
    if (reading->range_status != 11)
    {
        return VL53L0X_INVALID;
    }

    if (reading->distance_mm < VL53L0X_MIN_MM ||
        reading->distance_mm > VL53L0X_MAX_MM)
    {
        return VL53L0X_INVALID;
    }

    return VL53L0X_VALID;
}
