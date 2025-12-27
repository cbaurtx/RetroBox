#include "board_hal.h"
#include "board_pins_config.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_err.h"

static const char *TAG = "BOARD_HAL";

esp_err_t switch_i2s_input(int8_t source)
{
    int8_t sel_pin;
    get_i2smux_pin(&sel_pin);

    if (sel_pin > 0){
        gpio_reset_pin(sel_pin);
        gpio_set_direction(sel_pin, GPIO_MODE_OUTPUT);

        gpio_set_level(sel_pin, (int)source);

        ESP_LOGI(TAG, "I2S multiplexer switched to %s",
             source == I2S_INPUT_FROM_ESP32 ? "ESP32" : "EXTERNAL");
    return ESP_OK;
    }
    else {
        ESP_LOGI(TAG, "I2S multiplexing not supported on that board");
        return ESP_FAIL;
    }
}

esp_err_t toggle_i2s_input(void) {
    static int i2s_input = 0;  // default is ESP32S3
    esp_err_t err;
    err = switch_i2s_input(i2s_input);
    ESP_LOGI(TAG, "Switched I2S input to %x", i2s_input);
    i2s_input ^= 1;            // toggle i2s_input between 0 and 1
    return err;
    }
