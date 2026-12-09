#include <stdio.h>
#include <stdint.h>
#include "pico/stdlib.h"
#include "pico/error.h"
#include "hardware/i2c.h"
#include "hardware/gpio.h"

#define SCAN_TIMEOUT_US 10000

static void scan_bus(
    i2c_inst_t *bus,
    const char *name,
    uint sda,
    uint scl)
{
    i2c_init(bus, 100000);

    gpio_set_function(sda, GPIO_FUNC_I2C);
    gpio_set_function(scl, GPIO_FUNC_I2C);

    gpio_pull_up(sda);
    gpio_pull_up(scl);

    sleep_ms(100);

    printf("\nScanning %s: SDA GP%u, SCL GP%u\n",
           name, sda, scl);

    printf("Idle levels: SDA=%d SCL=%d\n",
           gpio_get(sda), gpio_get(scl));

    int found = 0;
    int timeouts = 0;

    for (int address = 0x08;
         address <= 0x77;
         address++)
    {
        uint8_t value = 0;

        int result = i2c_read_timeout_us(
            bus,
            (uint8_t)address,
            &value,
            1,
            false,
            SCAN_TIMEOUT_US
        );

        if (result == 1)
        {
            printf("Device detected: 0x%02X\n",
                   address);
            found++;
        }
        else if (result == PICO_ERROR_TIMEOUT)
        {
            printf("Timeout at 0x%02X\n",
                   address);
            timeouts++;
        }
    }

    printf("%s scan complete\n", name);
    printf("Devices detected: %d\n", found);
    printf("Timeouts: %d\n", timeouts);
}

int main(void)
{
    stdio_init_all();

    sleep_ms(3000);

    while (true)
    {
        printf("\n========================\n");
        printf("MARS ROVER I2C SCANNER\n");
        printf("========================\n");

        scan_bus(i2c0, "I2C0", 0, 1);
        scan_bus(i2c1, "I2C1", 6, 7);

        printf("\nScan cycle complete.\n");

        sleep_ms(5000);
    }
}
