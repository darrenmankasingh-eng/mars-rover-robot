#include "science_i2c.h"

#include <stdbool.h>
#include "hardware/gpio.h"
#include "hardware/i2c.h"
#include "pico/stdlib.h"

#define SCIENCE_SDA_PIN 6
#define SCIENCE_SCL_PIN 7
#define SCIENCE_I2C_HZ 100000

static bool initialized = false;

void science_i2c_init(void)
{
    if (initialized)
    {
        return;
    }

    i2c_init(i2c1, SCIENCE_I2C_HZ);

    gpio_set_function(
        SCIENCE_SDA_PIN, GPIO_FUNC_I2C
    );

    gpio_set_function(
        SCIENCE_SCL_PIN, GPIO_FUNC_I2C
    );

    gpio_pull_up(SCIENCE_SDA_PIN);
    gpio_pull_up(SCIENCE_SCL_PIN);

    sleep_ms(100);

    initialized = true;
}
