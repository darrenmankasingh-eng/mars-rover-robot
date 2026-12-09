#ifndef MARS_ROVER_MLX90614_H
#define MARS_ROVER_MLX90614_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    MLX90614_OK = 0,
    MLX90614_IO_ERROR,
    MLX90614_PEC_ERROR,
    MLX90614_INVALID,
    MLX90614_NOT_INITIALIZED
} mlx90614_result_t;

typedef struct {
    float ambient_c;
    float object_c;
} mlx90614_reading_t;

#define MLX_DIAG_COUNT 11

void mlx90614_get_diagnostics(int32_t *out);

bool mlx90614_init(void);

mlx90614_result_t mlx90614_read(
    mlx90614_reading_t *reading
);

#ifdef __cplusplus
}
#endif

#endif
