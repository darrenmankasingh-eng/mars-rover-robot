#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>

#include "pico/stdlib.h"
#include "ds18b20.h"

#define HEARTBEAT_PERIOD_MS 20

static const char *error_name(ds18b20_error_t error)
{
    switch (error) {
        case DS18B20_ERR_NONE:
            return "NONE";
        case DS18B20_ERR_BUS_LOW:
            return "BUS LOW";
        case DS18B20_ERR_NO_PRESENCE:
            return "NO PRESENCE";
        case DS18B20_ERR_CONVERSION:
            return "CONVERSION INCOMPLETE";
        case DS18B20_ERR_SENSOR_LOST:
            return "SENSOR LOST";
        case DS18B20_ERR_CRC:
            return "CRC MISMATCH";
        case DS18B20_ERR_INVALID_DATA:
            return "INVALID DATA";
        default:
            return "UNKNOWN";
    }
}

int main(void)
{
    stdio_init_all();
    sleep_ms(3000);

    ds18b20_init();

    printf("\n");
    printf("MARS ROVER ASYNC DS18B20 TEST\n");
    printf("Data pin: GP%d\n", DS18B20_PIN);
    printf("Target sample period: 1000 ms\n");
    printf("Simulated heartbeat: 20 ms\n");

    ds18b20_reading_t reading = {0};

    uint32_t heartbeat_count = 0;
    uint64_t max_poll_us = 0;
    uint64_t max_heartbeat_gap_us = 0;
    uint64_t last_heartbeat_us = time_us_64();

    absolute_time_t next_heartbeat =
        make_timeout_time_ms(HEARTBEAT_PERIOD_MS);

    absolute_time_t next_report =
        make_timeout_time_ms(1000);

    while (true) {

        uint64_t start_us = time_us_64();

        ds18b20_result_t result =
            ds18b20_poll(&reading);

        uint64_t elapsed_us =
            time_us_64() - start_us;

        if (elapsed_us > max_poll_us) {
            max_poll_us = elapsed_us;
        }

        if (result == DS18B20_NEW_SAMPLE) {

            printf("\nTemperature: %.2f C\n",
                   reading.temperature_c);

            printf("Temperature: %.2f F\n",
                   reading.temperature_c * 1.8f + 32.0f);

            printf("Successful samples: %" PRIu32 "\n",
                   reading.successful_samples);

            printf("Errors: %" PRIu32 "\n",
                   reading.errors);

        } else if (result == DS18B20_ERROR) {

            printf("\nDS18B20 ERROR: %s\n",
                   error_name(reading.last_error));

            printf("Successful samples: %" PRIu32 "\n",
                   reading.successful_samples);

            printf("Errors: %" PRIu32 "\n",
                   reading.errors);
        }

        if (time_reached(next_heartbeat)) {

            uint64_t now_us = time_us_64();

            uint64_t gap_us =
                now_us - last_heartbeat_us;

            if (gap_us > max_heartbeat_gap_us) {
                max_heartbeat_gap_us = gap_us;
            }

            last_heartbeat_us = now_us;
            heartbeat_count++;

            next_heartbeat = delayed_by_ms(
                next_heartbeat, HEARTBEAT_PERIOD_MS);

            if (time_reached(next_heartbeat)) {
                next_heartbeat = make_timeout_time_ms(
                    HEARTBEAT_PERIOD_MS);
            }
        }

        if (time_reached(next_report)) {

            printf("Heartbeat count: %" PRIu32 "\n",
                   heartbeat_count);

            printf("Maximum driver poll: %" PRIu64 " us\n",
                   max_poll_us);

            printf("Maximum heartbeat gap: %" PRIu64 " us\n",
                   max_heartbeat_gap_us);

            printf("--------------------------------\n");

            next_report = make_timeout_time_ms(1000);
        }

        sleep_ms(1);
    }
}
