/**
 * @file audio.h
 * @version 0.9
 * @author  Cbaurtx
 * @date    25.04.2025
 * @copyright cbaurtx
 * @license MIT License, read LICENSE.md
 * @brief ESP32-S3 audio functions to play and control http and spiffs streams
 * @details
 * Functions to initialze, change and destroy audio objects such as codec, audio
 * pipeline, sources (none, http & spiffs), i2s sink and decoders (mp3, aac,
 * ogg, flac). "none" sources silence. Also provides functions to get / set the
 * audio volume and to mute / unmute.
 */

#ifndef AUDIO_H
#define AUDIO_H

#include <esp_err.h>
#include <stdbool.h>

#include "audio_pipeline.h"
#include "board.h"

#define MAX_RETRIES 5

/**
 * aac = AAC Advanced Audio Coding  flc = FLAC Free Lossless Audio Codec
 * mp3 = MP3 MPEG-1 Audio Layer III or MPEG-2 Audio Layer III
 * ogg = OGG Vorbis
 * m3u = M3U playlist for MP3       pls = PLS museArc playlist
 * ext = by URI extension
**/
enum link_patterns {none, spif, aac, flc, mp3, ogg};
static const char *link_pattern_select[] = {"ACC", "FLAC", "MP3", "OGG"};
enum stream_types {http, https, spiffs};

#define MAX_NUM_URIS 5  // maximum number of URIs read from a playlist

// Struct for all the information we need on a stream
typedef struct stream_t {
    char name[16];
    char title[16];
    char uri[MAX_NUM_URIS][128];
    bool via_playlist;
    enum stream_types stream_type;
    enum link_patterns link_pattern;
} stream_t;


/**
 * @brief Initialize audio system
 * @details
 * Start codec, audio pipeline, create sources (none, http & spiffs), i2s sink
 * and decoders (mp3, aac, ogg, flac). "none" sources silence.
 * @return
 *         - ESP_OK
 *         - ESP_FAIL
 */
esp_err_t audio_init(void);


/**
 * @brief get the audio handle for the pipeline
 * @return
 *         Handle to the audio pipeline
 */
audio_pipeline_handle_t audio_get_pipeline(void);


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
esp_err_t audio_relink(enum link_patterns pattern, audio_event_iface_handle_t evt);


/**
 * @brief unlink (breakup) the audio pipeline
 * @details
 * Safe the current volume and set the audio volume to 0. Pause the audio
 * piepeline and break it up.
 * @return
 *         - ESP_OK
 *         - ESP_FAIL
 */
esp_err_t audio_unlink(void);


/**
 * @brief Set codec sampling rate to 44100kHz
 * @details
 * Set the i2s clock of the codec to 44100kHz, which is used to play files
 * (spiffs source).
 * @return
 *         - ESP_OK
 */
esp_err_t audio_std_sample_rate(void);


/**
 * @brief set the stream source uri (file path, http url)
 * @details
 * If the uri starts with "/spiffs/" then source is a file. In this case set
 * the uri of the spiffs reader, otherwise set the uri of the http reader
 *
 * @return
 *         - ESP_OK
 */
esp_err_t audio_set_uri(char *uri);


/**
 * @brief start (run) the audio pipeline
 * @return
 *         - ESP_OK
 *         - ESP_FAIL
 */
esp_err_t audio_start(void);


/**
 * @brief restart the audio pipeline (with http stream)
 * @details
 * Stop the http stream reader (audio source), reset its state, reset the
 * ringbuffer(so no void audio is played) and start (run) the stream reader
 * Only works with http streams.
 * @return
 *         - ESP_OK
 */
esp_err_t audio_http_restart(void);


/**
 * @brief pause the audio pipeline
 * @return
 *         - ESP_OK
 *         - ESP_FAIL
 */
esp_err_t audio_pause(void);


/**
 * @brief stop the audio pipeline
 * @return
 *         - ESP_OK
 */
esp_err_t audio_stop(void);


/**
 * @brief destroy the audio pipeline
 * @details
 * Terminate the audio pipeline and release all resources
 * @return
 *         - ESP_OK
 */
esp_err_t audio_terminate(void);




esp_err_t audio_toggle_codec_input(void);


/**
 * @brief Set the audio volume
 * @details
 * Only works if the hardware supports setting the volume. Otherwise do nothing
 * @return
 *         - ESP_OK
 */
esp_err_t audio_set_vol(unsigned int volume);


/**
 * @brief Get the audio volume
 * @details
 * Get the current audio volume setting
 * @return
 *         - ESP_OK
 */
esp_err_t audio_get_vol(int *volume);


/**
 * @brief Mute the audio
 * @details
 * Only works if the hardware supports muting. Otherwise do nothing
 * @return
 *         - ESP_OK
 */
esp_err_t audio_set_mute(bool mute);


/**
 * @brief Toggle mute (mute / unmute)
 * @details
 * Only works if the hardware supports muting. Otherwise do nothing
 * @return
 *         - ESP_OK
 */
esp_err_t audio_toggle_mute();


/**
 * @brief Handle audio event
 * @details
 * Called by the audio event handler, if it detects an audio information event.
 * Used to set the codec i2s clock to the sampling rate of the stream (reported
 * right after reading from the stream starts
 */
void handle_audio_info_event(void);

#endif
