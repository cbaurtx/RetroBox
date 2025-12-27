/**
 * @file pcm5102a.c
 * @version 0.9
 * @author  Cbaurtx
 * @date    21.04.2025
 * @copyright cbaurtx
 * @license MIT License, read LICENSE.md
 * @brief Driver for PMC5102A codec
 * @details
 * PCM5102A does not feature volume control, so calling volume functions has no
 * effect. The PCM5102A has no contol registers, so the control function is
 * needless.
 */

#include "pcm5102a.h"
#include "board.h"
#include "esp_log.h"
#include "audio_volume.h"

static const char* TAG = "pcm5102a.c";

#define PCM5102A_ASSERT(a, format, b, ...)                                                                             \
    if ((a) != 0)                                                                                                      \
    {                                                                                                                  \
        ESP_LOGE(TAG, format, ##__VA_ARGS__);                                                                          \
        return b;                                                                                                      \
    }

esp_err_t pcm5102a_ctrl(audio_hal_codec_mode_t mode, audio_hal_ctrl_t ctrl_state);
esp_err_t pcm5102a_config_iface(audio_hal_codec_mode_t mode, audio_hal_codec_i2s_iface_t* iface);

audio_hal_func_t AUDIO_CODEC_PCM5102A_DEFAULT_HANDLE = {
    .audio_codec_initialize   = pcm5102a_init,
    .audio_codec_deinitialize = pcm5102a_deinit,
    .audio_codec_ctrl         = pcm5102a_ctrl,
    .audio_codec_config_iface = pcm5102a_config_iface,
    .audio_codec_set_mute     = pcm5102a_set_mute,
    .audio_codec_set_volume   = pcm5102a_set_volume,
    .audio_codec_get_volume   = pcm5102a_get_volume,
    .audio_codec_enable_pa    = NULL,
    .audio_hal_lock           = NULL,
    .handle                   = NULL,
};

/**
 * @brief Initialize PCM5102A codec
 * @details
 * Only the GPIO pin for the mute signal needs to be setuo
 * @param[in] codec_cfg
 * @return
 *         - ESP_OK
 */
esp_err_t pcm5102a_init(audio_hal_codec_config_t* codec_cfg)
{
    esp_err_t err = ESP_OK;

    ESP_LOGI(TAG, "PCM5102 init mute pin");
    gpio_config_t io_conf;
    io_conf.pin_bit_mask = BIT64(MUTE_GPIO);
    io_conf.mode         = GPIO_MODE_OUTPUT;
    io_conf.intr_type    = GPIO_INTR_DISABLE;
    ESP_ERROR_CHECK_WITHOUT_ABORT(err = gpio_config(&io_conf));
    ESP_LOGI(TAG, "PCM5102 done init mute pin");
    return (err);
}

/**
 * @brief Set mute / unmute
 * @details
 * Set the mute GPIO to mute / unmute the PCM5102A
 * @return
 *         - ESP_OK
 */
esp_err_t pcm5102a_set_mute(bool enable)
{
    esp_err_t err = ESP_OK;

    if (enable)
    {
        ESP_LOGI(TAG, "mute");
        ESP_ERROR_CHECK_WITHOUT_ABORT(err = gpio_set_level(get_mute_gpio(), 0));
    }
    else
    {
        ESP_LOGI(TAG, "unmute");
        ESP_ERROR_CHECK_WITHOUT_ABORT(err = gpio_set_level(get_mute_gpio(), 1));
    }
    return (err);
}

/**
 * @brief Get mute state
 * @details
 * Get the state of the mute GPIO
 * @param[out] value muted / not muted
 * @return
 *         - ESP_OK
 */
esp_err_t pcm5102a_get_mute(int* value)
{
    *value = gpio_get_level(get_mute_gpio());
    ESP_LOGI(TAG, "Get mute value: 0x%x", *value);
    return (ESP_OK);
}

/**
 * @brief Deinitialize PCM5102A codec
 * @details
 * This function has no effect.
 * @return
 *         - ESP_OK
 */
esp_err_t pcm5102a_deinit(void)
{
    // nothing to do
    ESP_LOGW(TAG, "pcm5102a_deinit n.a.");
    return ESP_OK;
}

/**
 * @brief Control the PCM5102A codec
 * @details
 * This function has no effect.
 * @return
 *         - ESP_OK
 */
esp_err_t pcm5102a_ctrl(audio_hal_codec_mode_t mode, audio_hal_ctrl_t ctrl_state)
{
    // PCM5102 does not have control registers
    ESP_LOGW(TAG, "pcm5102a_ctrl n.a.");
    return ESP_OK;
}

esp_err_t pcm5102a_config_iface(audio_hal_codec_mode_t mode, audio_hal_codec_i2s_iface_t* iface)
{
    // TODO
    ESP_LOGW(TAG, "pcm5102a_config_iface not implemented");
    return ESP_OK;
}

/**
 * @brief Set volume
 * @details
 * This function has no effect as the PCM5102A has no volume control.
 * param[in] volume
 * @return
 *         - ESP_OK
 */
esp_err_t pcm5102a_set_volume(int volume)
{ // pcm5102a has no volume control
    ESP_LOGW(TAG, "PCM5102 does not support volume control");
    return ESP_OK;
}

/**
 * @brief Get volume
 * @details
 * This function sets the param volume tp -1 (invald)
 * param[in] volume
 * @return
 *         - ESP_OK
 */
esp_err_t pcm5102a_get_volume(int* volume)
{
    *volume = -1;
    ESP_LOGW(TAG, "PCM5102 does not support volume control");
    return ESP_OK;
}
