#include "mlx90614.h"
#include "science_i2c.h"

#include <stddef.h>
#include <math.h>
#include <stdio.h>
#include "hardware/i2c.h"
#include "hardware/gpio.h"

#define MLX90614_ADDRESS 0x5A
#define MLX90614_REG_AMBIENT 0x06
#define MLX90614_REG_OBJECT 0x07
#define MLX90614_TIMEOUT_US 3000

static bool initialized = false;
static int32_t diagnostics[MLX_DIAG_COUNT];

void mlx90614_get_diagnostics(int32_t *out)
{
    diagnostics[0] = initialized ? 1 : 0;
    diagnostics[9] = gpio_get(6);
    diagnostics[10] = gpio_get(7);

    for (int i = 0; i < MLX_DIAG_COUNT; i++)
    {
        out[i] = diagnostics[i];
    }
}

static uint8_t mlx90614_crc8(
    const uint8_t *data,
    size_t length)
{
    uint8_t crc = 0;

    for (size_t i = 0; i < length; i++)
    {
        crc ^= data[i];

        for (int bit = 0; bit < 8; bit++)
        {
            if (crc & 0x80)
            {
                crc = (uint8_t)((crc << 1) ^ 0x07);
            }
            else
            {
                crc = (uint8_t)(crc << 1);
            }
        }
    }

    return crc;
}

static mlx90614_result_t read_temperature_impl(
    uint8_t reg,
    float *temperature_c)
{
    uint8_t response[3] = {0};

    for (int i = 1; i <= 8; i++)
    {
        diagnostics[i] = -999;
    }

    diagnostics[1] = reg;

    *temperature_c = NAN;

    int written = i2c_write_timeout_us(
        i2c1,
        MLX90614_ADDRESS,
        &reg,
        1,
        true,
        MLX90614_TIMEOUT_US
    );

    diagnostics[2] = written;

    if (written != 1)
    {
        return MLX90614_IO_ERROR;
    }

    int received = i2c_read_timeout_us(
        i2c1,
        MLX90614_ADDRESS,
        response,
        sizeof(response),
        false,
        MLX90614_TIMEOUT_US
    );

    diagnostics[3] = received;

    if (received != (int)sizeof(response))
    {
        return MLX90614_IO_ERROR;
    }

    uint8_t pec_data[5] = {
        (uint8_t)(MLX90614_ADDRESS << 1),
        reg,
        (uint8_t)((MLX90614_ADDRESS << 1) | 1),
        response[0],
        response[1]
    };

    diagnostics[4] = response[0];
    diagnostics[5] = response[1];
    diagnostics[6] = response[2];
    diagnostics[7] =
        mlx90614_crc8(pec_data, sizeof(pec_data));

    if (mlx90614_crc8(pec_data, sizeof(pec_data))
        != response[2])
    {
        return MLX90614_PEC_ERROR;
    }

    uint16_t raw =
        (uint16_t)response[0] |
        ((uint16_t)response[1] << 8);

    if ((raw & 0x8000) || raw == 0)
    {
        return MLX90614_INVALID;
    }

    float value = raw * 0.02f - 273.15f;

    if (!isfinite(value))
    {
        return MLX90614_INVALID;
    }

    if (reg == MLX90614_REG_AMBIENT)
    {
        if (value < -40.0f || value > 125.0f)
        {
            return MLX90614_INVALID;
        }
    }
    else
    {
        if (value < -70.0f || value > 380.0f)
        {
            return MLX90614_INVALID;
        }
    }

    *temperature_c = value;

    return MLX90614_OK;
}

static mlx90614_result_t read_temperature(
    uint8_t reg,
    float *temperature_c)
{
    mlx90614_result_t result =
        read_temperature_impl(reg, temperature_c);

    diagnostics[8] = result;
    return result;
}

bool mlx90614_init(void)
{
    initialized = false;

    science_i2c_init();
    float ambient_c;
    float object_c;

    if (read_temperature(
            MLX90614_REG_AMBIENT,
            &ambient_c) != MLX90614_OK ||
        read_temperature(
            MLX90614_REG_OBJECT,
            &object_c) != MLX90614_OK)
    {
        printf("MLX90614 initialization failed\n");
        return false;
    }

    initialized = true;

    printf("MLX90614 initialized on I2C1\n");

    return true;
}

mlx90614_result_t mlx90614_read(
    mlx90614_reading_t *reading)
{
    if (reading == NULL)
    {
        return MLX90614_INVALID;
    }

    reading->ambient_c = NAN;
    reading->object_c = NAN;

    if (!initialized)
    {
        return MLX90614_NOT_INITIALIZED;
    }

    float ambient_c;
    float object_c;

    mlx90614_result_t result = read_temperature(
        MLX90614_REG_AMBIENT,
        &ambient_c
    );

    if (result != MLX90614_OK)
    {
        return result;
    }

    result = read_temperature(
        MLX90614_REG_OBJECT,
        &object_c
    );

    if (result != MLX90614_OK)
    {
        return result;
    }

    reading->ambient_c = ambient_c;
    reading->object_c = object_c;

    return MLX90614_OK;
}
