#ifndef DS18B20_H
#define DS18B20_H

#include <stdbool.h>
#include <stdint.h>

#define DS18B20_PIN 8

typedef enum {
    DS18B20_PENDING = 0,
    DS18B20_NEW_SAMPLE,
    DS18B20_ERROR
} ds18b20_result_t;

typedef enum {
    DS18B20_ERR_NONE = 0,
    DS18B20_ERR_BUS_LOW,
    DS18B20_ERR_NO_PRESENCE,
    DS18B20_ERR_CONVERSION,
    DS18B20_ERR_SENSOR_LOST,
    DS18B20_ERR_CRC,
    DS18B20_ERR_INVALID_DATA
} ds18b20_error_t;

typedef struct {
    float temperature_c;
    uint32_t successful_samples;
    uint32_t errors;
    ds18b20_error_t last_error;
} ds18b20_reading_t;

void ds18b20_init(void);

ds18b20_result_t ds18b20_poll(
    ds18b20_reading_t *reading);

#endif
