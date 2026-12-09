#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include "pico/stdlib.h"
#include "hardware/gpio.h"
#include "hardware/sync.h"

#define DS18B20_PIN 8

#define CMD_SKIP_ROM         0xCC
#define CMD_CONVERT_T        0x44
#define CMD_READ_SCRATCHPAD  0xBE

// Release the bus. External 4.7k pull-up drives it HIGH.
static void ow_release(void)
{
    gpio_set_dir(DS18B20_PIN, GPIO_IN);
}

// Open-drain operation: actively drive LOW only.
static void ow_low(void)
{
    gpio_put(DS18B20_PIN, 0);
    gpio_set_dir(DS18B20_PIN, GPIO_OUT);
}

// Reset bus and detect sensor presence.
static bool ow_reset(void)
{
    uint32_t irq = save_and_disable_interrupts();

    ow_low();
    busy_wait_us_32(480);

    ow_release();
    busy_wait_us_32(70);

    bool present = !gpio_get(DS18B20_PIN);

    busy_wait_us_32(410);

    restore_interrupts(irq);

    return present && gpio_get(DS18B20_PIN);
}

// Write one bit.
static void ow_write_bit(bool bit)
{
    uint32_t irq = save_and_disable_interrupts();

    ow_low();

    if (bit) {
        busy_wait_us_32(6);
        ow_release();
        busy_wait_us_32(64);
    } else {
        busy_wait_us_32(60);
        ow_release();
        busy_wait_us_32(10);
    }

    restore_interrupts(irq);
}

// Read one bit.
static bool ow_read_bit(void)
{
    uint32_t irq = save_and_disable_interrupts();

    ow_low();
    busy_wait_us_32(3);

    ow_release();
    busy_wait_us_32(10);

    bool bit = gpio_get(DS18B20_PIN);

    busy_wait_us_32(57);

    restore_interrupts(irq);

    return bit;
}

// 1-Wire transmits least significant bit first.
static void ow_write_byte(uint8_t value)
{
    for (int i = 0; i < 8; i++) {
        ow_write_bit(value & 0x01);
        value >>= 1;
    }
}

static uint8_t ow_read_byte(void)
{
    uint8_t value = 0;

    for (int i = 0; i < 8; i++) {
        if (ow_read_bit()) {
            value |= (1u << i);
        }
    }

    return value;
}

// Dallas/Maxim CRC-8.
static uint8_t ds18b20_crc8(
    const uint8_t *data, int length)
{
    uint8_t crc = 0;

    for (int i = 0; i < length; i++) {
        uint8_t value = data[i];

        for (int j = 0; j < 8; j++) {
            uint8_t mix = (crc ^ value) & 0x01;

            crc >>= 1;

            if (mix) {
                crc ^= 0x8C;
            }

            value >>= 1;
        }
    }

    return crc;
}

int main(void)
{
    stdio_init_all();

    gpio_init(DS18B20_PIN);
    gpio_disable_pulls(DS18B20_PIN);
    ow_release();

    sleep_ms(3000);

    unsigned int samples = 0;
    unsigned int errors = 0;

    while (true) {
        printf("\n================================\n");
        printf("MARS ROVER DS18B20 SENSOR TEST\n");
        printf("================================\n");
        printf("Data pin: GP%d\n", DS18B20_PIN);

        bool idle = gpio_get(DS18B20_PIN);

        printf("Bus idle: %s\n",
               idle ? "HIGH" : "LOW");

        if (!idle) {
            errors++;
            printf("ERROR: Bus stuck LOW\n");
            sleep_ms(2000);
            continue;
        }

        if (!ow_reset()) {
            errors++;
            printf("ERROR: No sensor presence\n");
            sleep_ms(2000);
            continue;
        }

        printf("Sensor presence: DETECTED\n");

        // Start temperature conversion.
        ow_write_byte(CMD_SKIP_ROM);
        ow_write_byte(CMD_CONVERT_T);

        // Allow full 12-bit conversion time.
        sleep_ms(800);

        if (!ow_read_bit()) {
            errors++;
            printf("ERROR: Conversion not complete\n");
            sleep_ms(2000);
            continue;
        }

        if (!ow_reset()) {
            errors++;
            printf("ERROR: Sensor lost after conversion\n");
            sleep_ms(2000);
            continue;
        }

        ow_write_byte(CMD_SKIP_ROM);
        ow_write_byte(CMD_READ_SCRATCHPAD);

        uint8_t scratchpad[9];

        printf("Scratchpad:");

        for (int i = 0; i < 9; i++) {
            scratchpad[i] = ow_read_byte();
            printf(" %02X", scratchpad[i]);
        }

        printf("\n");

        uint8_t crc = ds18b20_crc8(scratchpad, 8);

        if (crc != scratchpad[8]) {
            errors++;
            printf("ERROR: CRC mismatch\n");
            printf("Expected: %02X Received: %02X\n",
                   crc, scratchpad[8]);
            sleep_ms(2000);
            continue;
        }

        printf("CRC: PASS\n");

        int16_t raw = (int16_t)(
            ((uint16_t)scratchpad[1] << 8) |
            scratchpad[0]);

        float temperature_c = raw / 16.0f;

        if (temperature_c < -55.0f ||
            temperature_c > 125.0f) {
            errors++;
            printf("ERROR: Temperature out of range\n");
            sleep_ms(2000);
            continue;
        }

        samples++;

        printf("Temperature: %.2f C\n", temperature_c);
        printf("Temperature: %.2f F\n",
               temperature_c * 1.8f + 32.0f);

        if (raw == 0x0550) {
            printf("WARNING: 85 C reading; "
                   "verify conversion and power\n");
        }

        printf("Successful samples: %u\n", samples);
        printf("Errors: %u\n", errors);

        sleep_ms(2000);
    }
}
