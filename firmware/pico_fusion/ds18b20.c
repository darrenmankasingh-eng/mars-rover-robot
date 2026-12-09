#include "ds18b20.h"

#include <math.h>
#include "pico/stdlib.h"
#include "hardware/gpio.h"
#include "hardware/sync.h"

#define CMD_SKIP_ROM         0xCC
#define CMD_CONVERT_T        0x44
#define CMD_READ_SCRATCHPAD  0xBE

#define CONVERSION_MS       800
#define SAMPLE_PERIOD_MS   1000
#define ERROR_RETRY_MS     1000

typedef enum {
    STATE_IDLE = 0,
    STATE_CONVERTING
} driver_state_t;

static driver_state_t state;

static absolute_time_t next_start;
static absolute_time_t conversion_deadline;

static uint32_t samples;
static uint32_t errors;

static void ow_release(void)
{
    gpio_set_dir(DS18B20_PIN, GPIO_IN);
}

static void ow_low(void)
{
    gpio_put(DS18B20_PIN, 0);
    gpio_set_dir(DS18B20_PIN, GPIO_OUT);
}

static bool ow_reset(void)
{
    uint32_t irq = save_and_disable_interrupts();

    ow_low();
    busy_wait_us_32(480);

    ow_release();
    busy_wait_us_32(70);

    bool present = !gpio_get(DS18B20_PIN);

    restore_interrupts(irq);

    busy_wait_us_32(410);

    return present && gpio_get(DS18B20_PIN);
}

static void ow_write_bit(bool bit)
{
    uint32_t irq = save_and_disable_interrupts();

    ow_low();

    if (bit) {
        busy_wait_us_32(6);
        ow_release();
        restore_interrupts(irq);
        busy_wait_us_32(64);
    } else {
        busy_wait_us_32(60);
        ow_release();
        restore_interrupts(irq);
        busy_wait_us_32(10);
    }
}

static bool ow_read_bit(void)
{
    uint32_t irq = save_and_disable_interrupts();

    ow_low();
    busy_wait_us_32(3);

    ow_release();
    busy_wait_us_32(10);

    bool bit = gpio_get(DS18B20_PIN);

    restore_interrupts(irq);

    busy_wait_us_32(57);

    return bit;
}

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

static uint8_t crc8(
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

static ds18b20_result_t report_error(
    ds18b20_reading_t *reading,
    ds18b20_error_t error)
{
    errors++;

    reading->temperature_c = NAN;
    reading->successful_samples = samples;
    reading->errors = errors;
    reading->last_error = error;

    ow_release();

    state = STATE_IDLE;
    next_start = make_timeout_time_ms(ERROR_RETRY_MS);

    return DS18B20_ERROR;
}

void ds18b20_init(void)
{
    gpio_init(DS18B20_PIN);
    gpio_disable_pulls(DS18B20_PIN);
    ow_release();

    samples = 0;
    errors = 0;

    state = STATE_IDLE;
    next_start = make_timeout_time_ms(10);
}

ds18b20_result_t ds18b20_poll(
    ds18b20_reading_t *reading)
{
    if (!reading) {
        return DS18B20_ERROR;
    }

    if (state == STATE_IDLE) {

        if (!time_reached(next_start)) {
            return DS18B20_PENDING;
        }

        if (!gpio_get(DS18B20_PIN)) {
            return report_error(
                reading, DS18B20_ERR_BUS_LOW);
        }

        if (!ow_reset()) {
            return report_error(
                reading, DS18B20_ERR_NO_PRESENCE);
        }

        ow_write_byte(CMD_SKIP_ROM);
        ow_write_byte(CMD_CONVERT_T);

        conversion_deadline =
            make_timeout_time_ms(CONVERSION_MS);

        next_start =
            make_timeout_time_ms(SAMPLE_PERIOD_MS);

        state = STATE_CONVERTING;

        return DS18B20_PENDING;
    }

    if (!time_reached(conversion_deadline)) {
        return DS18B20_PENDING;
    }

    if (!ow_read_bit()) {
        return report_error(
            reading, DS18B20_ERR_CONVERSION);
    }

    if (!ow_reset()) {
        return report_error(
            reading, DS18B20_ERR_SENSOR_LOST);
    }

    ow_write_byte(CMD_SKIP_ROM);
    ow_write_byte(CMD_READ_SCRATCHPAD);

    uint8_t scratchpad[9];

    bool all_zero = true;
    bool all_ff = true;

    for (int i = 0; i < 9; i++) {
        scratchpad[i] = ow_read_byte();

        if (scratchpad[i] != 0x00) {
            all_zero = false;
        }

        if (scratchpad[i] != 0xFF) {
            all_ff = false;
        }
    }

    if (all_zero || all_ff) {
        return report_error(
            reading, DS18B20_ERR_INVALID_DATA);
    }

    if (crc8(scratchpad, 8) != scratchpad[8]) {
        return report_error(
            reading, DS18B20_ERR_CRC);
    }

    int16_t raw = (int16_t)(
        ((uint16_t)scratchpad[1] << 8) |
        scratchpad[0]);

    float temperature_c = raw / 16.0f;

    if (temperature_c < -55.0f ||
        temperature_c > 125.0f ||
        raw == 0x0550) {

        return report_error(
            reading, DS18B20_ERR_INVALID_DATA);
    }

    samples++;

    reading->temperature_c = temperature_c;
    reading->successful_samples = samples;
    reading->errors = errors;
    reading->last_error = DS18B20_ERR_NONE;

    state = STATE_IDLE;

    return DS18B20_NEW_SAMPLE;
}
