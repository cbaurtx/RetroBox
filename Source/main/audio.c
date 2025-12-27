/**
 * @file audio.c
 * @version 0.9
 * @author  Cbaurtx
 * @date    21.04.2025
 * @license MIT License, read LICENSE.md
 * @brief ESP32-S3 audio functions to play and control http and spiffs streams
 * @details
 * Functions to initialze, change and destroy audio objects such as codec, audio
 * pipeline, sources (none, http & spiffs), i2s sink and decoders (mpr, aac,
 * ogg, flac). "none" sources silence.
 */

#include "audio.h"

#include "audio_common.h"
#include "audio_element.h"
#include "audio_event_iface.h"
#include "audio_hal.h"
#include "audio_pipeline.h"

#include "esp_check.h"
#include "esp_err.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/task.h"

#include "aac_decoder.h"
#include "audio_common.h"
#include "audio_element.h"
#include "audio_event_iface.h"
#include "flac_decoder.h"
#include "http_stream.h"
#include "i2s_stream.h"
#include "mp3_decoder.h"
#include "ogg_decoder.h"
#include "spiffs_stream.h"

#include "sdkconfig.h"
#include <string.h>

#include "board.h"
#include "esp_peripherals.h"
#include "periph_spiffs.h"
#include "periph_wifi.h"

static const char* TAG = "audio.c";

// Link patterns for the audio pipeline. Each pattern holds source decoder sink
static const char* link_tags[][3] = {{"none", "mp3", "i2s"},  {"spif", "mp3", "i2s"}, {"http", "aac", "i2s"},
                                     {"http", "flac", "i2s"}, {"http", "mp3", "i2s"}, {"http", "ogg", "i2s"}};
// Strings used to address link patterns
static const char* link_patterns_s[] = {"none", "spif", "aac", "flac", "mp3", "ogg"};

// Global audio recources
static audio_pipeline_handle_t pipeline;
static audio_element_handle_t  none_stream_reader, http_stream_reader, spiffs_stream_reader, i2s_stream_writer,
    mp3_decoder;
static audio_element_handle_t ogg_decoder, aac_decoder, flac_decoder;
static audio_board_handle_t   board_handle;
static int                    tag_pattern_index;

/**
 * @brief Initialize audio system
 * @details
 * Start codec, audio pipeline, create sources (none, http & spiffs), i2s sink
 * and decoders (mp3, aac, ogg, flac). "none" sources silence.
 * @return
 *         - ESP_OK
 *         - ESP_FAIL
 */
esp_err_t audio_init(void)
{
    esp_err_t err, all_err = ESP_OK;
    tag_pattern_index = 0;

    ESP_LOGI(TAG, "[ 1 ] Start audio codec chip");
    board_handle = audio_board_init();
    ESP_LOGI(TAG, "[ 1.1] Return from audio board init");
    ESP_ERROR_CHECK_WITHOUT_ABORT(
        err = audio_hal_ctrl_codec(board_handle->audio_hal, AUDIO_HAL_CODEC_MODE_DECODE, AUDIO_HAL_CTRL_START));
    all_err = err;
    ESP_LOGI(TAG, "[2.0] Create audio pipeline for playback");
    audio_pipeline_cfg_t pipeline_cfg = DEFAULT_AUDIO_PIPELINE_CONFIG();
    pipeline                          = audio_pipeline_init(&pipeline_cfg);
    mem_assert(pipeline);

    ESP_LOGI(TAG, "[2.1] Create none stream (silence)");
    i2s_stream_cfg_t i2s_reader_cfg = I2S_STREAM_CFG_DEFAULT();
    i2s_reader_cfg.type             = AUDIO_STREAM_READER;
    none_stream_reader              = i2s_stream_init(&i2s_reader_cfg);

    ESP_LOGI(TAG, "[2.2] Create http stream to read data");
    http_stream_cfg_t http_cfg = HTTP_STREAM_CFG_DEFAULT();
    http_cfg.out_rb_size       = 2048 * 1024;
    http_stream_reader         = http_stream_init(&http_cfg);

    ESP_LOGI(TAG, "[2.3] Create spiffs stream");
    spiffs_stream_cfg_t flash_cfg = SPIFFS_STREAM_CFG_DEFAULT();
    flash_cfg.type                = AUDIO_STREAM_READER;
    flash_cfg.out_rb_size         = 128 * 1024; // size of largest announcement file
    spiffs_stream_reader          = spiffs_stream_init(&flash_cfg);

    ESP_LOGI(TAG, "[2.4] Create i2s stream to write data to codec chip");
    i2s_stream_cfg_t i2s_cfg = I2S_STREAM_CFG_DEFAULT();
    i2s_cfg.type             = AUDIO_STREAM_WRITER;
    i2s_stream_writer        = i2s_stream_init(&i2s_cfg);

    ESP_LOGI(TAG, "[2.5] Create decoder set to decode audio filea");
    mp3_decoder_cfg_t mp3_cfg = DEFAULT_MP3_DECODER_CONFIG();
    mp3_decoder               = mp3_decoder_init(&mp3_cfg);
#ifdef FORCE_MONO
    // Set output channel to mono
    audio_element_info_t mp3_info = {0};
    mp3_info.channels             = 1; // Set to mono
    ESP_ERROR_CHECK_WITHOUT_ABORT(err = audio_element_setinfo(mp3_decoder, &mp3_info));
    all_err |= err;
#endif

    aac_decoder_cfg_t aac_cfg = DEFAULT_AAC_DECODER_CONFIG();
    aac_decoder               = aac_decoder_init(&aac_cfg);
#ifdef FORCE_MONO
    // Set output channel to mono
    audio_element_info_t aac_info = {0};
    aac_info.channels             = 1; // Set to mono
    ESP_ERROR_CHECK_WITHOUT_ABORT(err = audio_element_setinfo(aac_decoder, &aac_info));
    all_err |= err;
#endif

    ogg_decoder_cfg_t ogg_cfg = DEFAULT_OGG_DECODER_CONFIG();
    ogg_decoder               = ogg_decoder_init(&ogg_cfg);
#ifdef FORCE_MONO
    // Set output channel to mono
    audio_element_info_t ogg_info = {0};
    ogg_info.channels             = 1; // Set to mono
    ESP_ERROR_CHECK_WITHOUT_ABORT(err = audio_element_setinfo(ogg_decoder, &ogg_info));
    all_err |= err;
#endif

    flac_decoder_cfg_t flac_cfg = DEFAULT_FLAC_DECODER_CONFIG();
    flac_decoder                = flac_decoder_init(&flac_cfg);
#ifdef FORCE_MONO
    // Set output channel to mono
    audio_element_info_t flac_info = {0};
    flac_info.channels             = 1; // Set to mono
    ESP_ERROR_CHECK_WITHOUT_ABORT(err = audio_element_setinfo(flac_decoder, &flac_info));
    all_err |= err;
#endif

    /* Register all audio elements to the pipeline, even if they are not used.
     * This allows to dynamically link and relink the elements without stopping or
     * destroying the audio pipeline
     */
    ESP_LOGI(TAG, "[2.6] Register all elements to audio pipeline");
    ESP_ERROR_CHECK_WITHOUT_ABORT(err = audio_pipeline_register(pipeline, none_stream_reader, "none"));
    all_err |= err;
    ESP_ERROR_CHECK_WITHOUT_ABORT(err = audio_pipeline_register(pipeline, http_stream_reader, "http"));
    all_err |= err;
    ESP_ERROR_CHECK_WITHOUT_ABORT(err = audio_pipeline_register(pipeline, spiffs_stream_reader, "spif"));
    all_err |= err;
    ESP_ERROR_CHECK_WITHOUT_ABORT(err = audio_pipeline_register(pipeline, mp3_decoder, "mp3"));
    all_err |= err;
    ESP_ERROR_CHECK_WITHOUT_ABORT(err = audio_pipeline_register(pipeline, aac_decoder, "aac"));
    all_err |= err;
    ESP_ERROR_CHECK_WITHOUT_ABORT(err = audio_pipeline_register(pipeline, ogg_decoder, "ogg"));
    all_err |= err;
    ESP_ERROR_CHECK_WITHOUT_ABORT(err = audio_pipeline_register(pipeline, flac_decoder, "flac"));
    all_err |= err;
    ESP_ERROR_CHECK_WITHOUT_ABORT(err = audio_pipeline_register(pipeline, i2s_stream_writer, "i2s"));
    all_err |= err;
    ESP_ERROR_CHECK_WITHOUT_ABORT(err = audio_pipeline_link(pipeline, &link_tags[none][0], 3));
    all_err |= err;
    if (err == ESP_OK)
        ESP_LOGI(TAG, "Linked pipeline with decoder %s", link_tags[none][1]);
    else
        ESP_LOGE(TAG, "Pipeline link error: %x", err);
    return all_err;
}

/**
 * @brief unlink (breakup) the audio pipeline
 * @details
 * Safe the current volume and set the audio volume to 0. Pause the audio
 * piepeline and break it up.
 * @return
 *         - ESP_OK
 *         - ESP_FAIL
 */
esp_err_t audio_unlink(void)
{
    esp_err_t err, all_err;

    ESP_LOGI(TAG, "Unlinking audio pipeline");
    ESP_ERROR_CHECK_WITHOUT_ABORT(err = audio_pause());
    all_err = err;
    ESP_ERROR_CHECK_WITHOUT_ABORT(err = audio_pipeline_breakup_elements(pipeline, http_stream_reader));
    all_err |= err;

    return all_err;
};

/**
 * @brief relink the audio pipeline
 * @details
 * Reset the audio ring buffer, so void audio is not played. Relink the audio
 * pipeline and set the audio event listener. If the relinking fails, even after
 * multiple retries soft reset the ESP32 so we do not hang forever.
 * @return
 *         - ESP_OK
 *         - ESP_FAIL
 */
esp_err_t audio_relink(enum link_patterns pattern, audio_event_iface_handle_t evt)
{
    esp_err_t err = ESP_OK;
    int       retry;

    ESP_LOGI(TAG, "Change audio format to: '%s'", link_tags[pattern][1]);

    ESP_RETURN_ON_ERROR(err = audio_element_reset_output_ringbuf(http_stream_reader), TAG,
                        "Audio pipeline reset ring buffer failed");
    ESP_LOGI(TAG, "http stream ringbuffer reset");

    tag_pattern_index = pattern;
    ESP_RETURN_ON_ERROR(err = audio_pipeline_relink(pipeline, &link_tags[pattern][0], 3), TAG,
                        "Audio pipeline relink failed");
    ESP_LOGI(TAG, "Pipeline was relinked");

    ESP_LOGI(TAG, "New audio format: %s", link_tags[pattern][1]);
    ESP_RETURN_ON_ERROR(err = audio_pipeline_set_listener(audio_get_pipeline(), evt), TAG,
                        "Setting audio pipeline listener failed");
    ESP_LOGI(TAG, "Pipeline event listener set");

    ESP_RETURN_ON_ERROR(err = audio_pipeline_run(pipeline), TAG, "Audio pipeline run failed");
    ESP_LOGI(TAG, "Audio pipeline run OK");

    for (retry = 0; retry < MAX_RETRIES; retry++)
    {
        err = audio_pipeline_resume(pipeline);
        if (err == ESP_OK)
            break;
        else
        {
            ESP_LOGE(TAG, "Audio pipeline resume timeout or failed with error code: %d", err);
            ESP_LOGI(TAG, "Retry nr. %d resume", retry);

            if (retry >= MAX_RETRIES - 1)
            {
                ESP_LOGI(TAG, "Failed miserably, reset ESP32-S3");
                esp_restart();
            }
        }
    }
    return err;
};

/**
 * @brief get the audio handle for the pipeline
 * @return
 *         Handle to the audio pipeline
 */
audio_pipeline_handle_t audio_get_pipeline(void)
{
    return pipeline;
}

/**
 * @brief start (run) the audio pipeline
 * @return
 *         - ESP_OK
 *         - ESP_FAIL
 */
esp_err_t audio_start(void)
{
    esp_err_t err;

    ESP_RETURN_ON_ERROR(err = audio_pipeline_run(pipeline), TAG, "Pipeline run failed");
    ESP_LOGI(TAG, "Pipeline run OK");
    return ESP_OK;
};

/**
 * @brief restart the audio pipeline (with http stream)
 * @details
 * Stop the http stream reader (audio source), reset its state, reset the
 * ringbuffer(so no void audio is played) and start (run) the stream reader
 * Only works with http streams.
 * @return
 *         - ESP_OK
 */
esp_err_t audio_http_restart(void)
{
    esp_err_t err, all_err;

    ESP_ERROR_CHECK_WITHOUT_ABORT(err = audio_element_stop(http_stream_reader));
    all_err = err;
    ESP_ERROR_CHECK_WITHOUT_ABORT(err = audio_element_reset_state(http_stream_reader));
    all_err |= err;
    ESP_ERROR_CHECK_WITHOUT_ABORT(err = audio_element_reset_output_ringbuf(http_stream_reader));
    all_err |= err;
    ESP_ERROR_CHECK_WITHOUT_ABORT(err = audio_element_run(http_stream_reader));
    all_err |= err;

    return all_err;
}

/**
 * @brief set the stream source uri (file path, http url)
 * @details
 * If the uri starts with "/spiffs/" then source is a file. In this case set
 * the uri of the spiffs reader, otherwise set the uri of the http reader
 *
 * @return
 *         - ESP_OK
 *         - ESP_FAIL
 */
esp_err_t audio_set_uri(char* uri)
{
    esp_err_t err;

    if (strncmp(uri, "/spiffs/", 8) == 0)
    {
        ESP_ERROR_CHECK_WITHOUT_ABORT(err = audio_element_set_uri(spiffs_stream_reader, uri));
        ESP_LOGI(TAG, "Set spiff URI to %s", uri);
    }
    else
    {
        ESP_ERROR_CHECK_WITHOUT_ABORT(err = audio_element_set_uri(http_stream_reader, uri));
        ESP_LOGI(TAG, "Set http URI to %s", uri);
    }
    return err;
};

/**
 * @brief pause the audio pipeline
 * @return
 *         - ESP_OK
 *         - ESP_FAIL
 */
esp_err_t audio_pause(void)
{
    esp_err_t err;

    ESP_ERROR_CHECK_WITHOUT_ABORT(err = audio_pipeline_pause(pipeline));
    return err;
};

/**
 * @brief stop the audio pipeline
 * @return
 *         - ESP_OK
 */
esp_err_t audio_stop(void)
{
    esp_err_t err, all_err;

    ESP_ERROR_CHECK_WITHOUT_ABORT(err = audio_pipeline_stop(pipeline));
    all_err = err;
    ESP_ERROR_CHECK_WITHOUT_ABORT(err = audio_pipeline_wait_for_stop(pipeline));
    all_err |= err;

    return all_err;
};


esp_err_t audio_toggle_codec_input(void)
{
 return audio_board_codec_input_toogle();
}

/**
 * @brief destroy the audio pipeline
 * @details
 * Terminate the audio pipeline and release all resources
 * @return
 *         - ESP_OK
 */
esp_err_t audio_terminate(void)
{
    esp_err_t err, all_err;

    ESP_ERROR_CHECK_WITHOUT_ABORT(err = audio_pipeline_terminate(pipeline));
    all_err = err;

    /* Terminate the pipeline before removing the listener */
    ESP_ERROR_CHECK_WITHOUT_ABORT(err = audio_pipeline_unregister(pipeline, http_stream_reader));
    all_err |= err;
    ESP_ERROR_CHECK_WITHOUT_ABORT(err = audio_pipeline_unregister(pipeline, i2s_stream_writer));
    all_err |= err;
    ESP_ERROR_CHECK_WITHOUT_ABORT(err = audio_pipeline_unregister(pipeline, mp3_decoder));
    all_err |= err;
    ESP_ERROR_CHECK_WITHOUT_ABORT(err = audio_pipeline_remove_listener(pipeline));
    all_err |= err;

    /* Release all resources */
    ESP_ERROR_CHECK_WITHOUT_ABORT(err = audio_pipeline_deinit(pipeline));
    all_err |= err;
    ESP_ERROR_CHECK_WITHOUT_ABORT(err = audio_element_deinit(http_stream_reader));
    all_err |= err;
    ESP_ERROR_CHECK_WITHOUT_ABORT(err = audio_element_deinit(i2s_stream_writer));
    all_err |= err;
    ESP_ERROR_CHECK_WITHOUT_ABORT(err = audio_element_deinit(mp3_decoder));
    all_err |= err;

    return all_err;
};

/**
 * @brief Set the audio volume
 * @details
 * Only works if the hardware supports setting the volume. Otherwise do nothing
 * @return
 *         - ESP_OK
 */
esp_err_t audio_set_vol(unsigned int volume)
{
    esp_err_t err;

    ESP_ERROR_CHECK_WITHOUT_ABORT(err = audio_hal_set_volume(board_handle->audio_hal, volume));
    return err;
};

/**
 * @brief Get the audio volume
 * @details
 * Get the current audio volume setting
 * @return
 *         - ESP_OK
 */
esp_err_t audio_get_vol(int* volume)
{
    esp_err_t err;

    ESP_ERROR_CHECK_WITHOUT_ABORT(err = audio_hal_get_volume(board_handle->audio_hal, volume));
    return err;
};

/**
 * @brief Mute the audio
 * @details
 * Only works if the hardware supports muting. Otherwise do nothing
 * @return
 *         - ESP_OK
 */
esp_err_t audio_set_mute(bool mute)
{
 esp_err_t err;

    ESP_ERROR_CHECK_WITHOUT_ABORT(err = audio_hal_set_mute(board_handle->audio_hal, mute));
    return err;
};

/**
 * @brief Toggle mute (mute / unmute)
 * @details
 * Only works if the hardware supports muting. Otherwise do nothing
 * @return
 *         - ESP_OK
 */
esp_err_t audio_toggle_mute(void)
{
    static bool s_mute = false;
    esp_err_t   err;

    s_mute = !s_mute;
    ESP_ERROR_CHECK_WITHOUT_ABORT(err = audio_set_mute(s_mute));
    return err;
};

/**
 * @brief Set codec sampling rate to 44100kHz
 * @details
 * Set the i2s clock of the codec to 44100kHz.
 * @return
 *         - ESP_OK
 */
esp_err_t audio_std_sample_rate(void)
{
    esp_err_t err;

    ESP_ERROR_CHECK_WITHOUT_ABORT(err = i2s_stream_set_clk(i2s_stream_writer, 44100, 16, 2));
    return err;
}

/**
 * @brief Handle audio event
 * @details
 * Called by the audio event handler, if it detects an audio information event.
 * Used to set the codec i2s clock to the sampling rate of the stream (reported
 * right after reading from the stream starts
 */
void handle_audio_info_event(void)
{
    ESP_LOGI(TAG, "Audio information event");
    ESP_LOGI(TAG, "Tag pattern index: %d", tag_pattern_index);
    ESP_LOGI(TAG, "Codec tag: %s", link_tags[tag_pattern_index][1]);
    ESP_LOGI(TAG, "Sink tag: %s", link_tags[tag_pattern_index][2]);
    audio_element_handle_t decoder = audio_pipeline_get_el_by_tag(pipeline, link_tags[tag_pattern_index][1]);
    audio_element_handle_t sink    = audio_pipeline_get_el_by_tag(pipeline, link_tags[tag_pattern_index][2]);

    audio_element_info_t info;
    ESP_ERROR_CHECK_WITHOUT_ABORT(audio_element_getinfo(decoder, &info));
    ESP_LOGI(TAG, "New stream format: %d Hz, %d ch", info.sample_rates, info.channels);
    ESP_ERROR_CHECK_WITHOUT_ABORT(audio_element_setinfo(sink, &info));
    ESP_ERROR_CHECK_WITHOUT_ABORT(i2s_stream_set_clk(i2s_stream_writer, info.sample_rates, 16, info.channels));
};
