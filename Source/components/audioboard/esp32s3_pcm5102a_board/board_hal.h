#ifndef BOARD_HAL_H
#define BOARD_HAL_H

#ifdef __cplusplus
extern "C" {
#endif

#include "esp_err.h"

#ifdef CONFIG_ESP32S3_PCM5102AMUX_BOARD
#define HAS_I2S_MUX 1
#endif

typedef enum {
    I2S_INPUT_FROM_ESP32 = 1,
    I2S_INPUT_FROM_EXTERNAL = 0
} i2s_input_source_t;

esp_err_t switch_i2s_input(int8_t source);

esp_err_t toggle_i2s_input(void);


#ifdef __cplusplus
}
#endif

#endif
