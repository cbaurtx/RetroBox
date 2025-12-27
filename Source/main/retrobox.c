/**
 * @file retrobox.c
 * @version 0.9
 * @author  Cbaurtx
 * @date    27.12.2025
 * @copyright cbaurtx
 * @license Read LICENSE.md
 * @brief RetroBox internet audio client.
 * @details
 * RetroBox is an internet audio client. It can change station and set the
 * audio volume (if supported by the codec). Also supports IR remote control.
 * Uses the Espressif ADF audio framework.
 */

#include "audio.h"
#include "audio_event_iface.h"

#include "esp_err.h"
#include "esp_log.h"
#include "esp_task.h"
#include "esp_wifi.h"
#include "flac_decoder.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/task.h"

#include "i2c_rot_btn.h"
#include "ir.h"
#include "web_ui.h"

#include "nvs_flash.h"
#include "sdkconfig.h"
#include <stdbool.h>
#include <string.h>

#include "board.h"
#include "esp_peripherals.h"
#include "net_connect.h"
#include "periph_wifi.h"
#include "sdkconfig.h"
#include "esp_netif.h"
#include "playlist.h"
#include "stations.h"
#include "storage.h"

#define WIFI_CONNECT_TIMEOUT 10000 / portTICK_PERIOD_MS

#define NO_NETWORK "no_network.mp3"
#define STATION_FILE_NAME "/spiffs/stations"

static const char* TAG = "retrobox.c";

static stream_t station __attribute__((section(".dram1"))); // Place in PSRAM
#define BUFFER_SIZE 16384
static char buffer[BUFFER_SIZE] __attribute__((section(".dram1"))); // Place in PSRAM

esp_err_t change_station(int station_num, audio_event_iface_handle_t evt)
{

    esp_err_t err;

    get_station(&station, station_num);
    ESP_LOGI(TAG, "Change to station: %s", station.name);

    if (station.via_playlist)
    {
        ESP_LOGI(TAG, "Fetching playlist from URI: %s", station.uri[0]);
        playlist_fetch(station.uri[0], &buffer[0], BUFFER_SIZE);
        ESP_LOGI(TAG, "Parse playlist\n%s\n", &buffer[0]);
        auto_get_uris(buffer, &station);
    }

    ESP_LOGI(TAG, "Tune station to URI: %s", station.uri[0]);
    audio_set_mute(true);
    audio_unlink();
    err = audio_set_uri(station.uri[0]);
    ESP_LOGI(TAG, "Audio pipeline set URI %d", err);
    err = audio_relink(station.link_pattern, evt);
    ESP_LOGI(TAG, "Audio pipeline relink %d", err);
    audio_set_mute(false);

    return err;
};

esp_err_t announce_station(int station_num, audio_event_iface_handle_t evt)
{

    esp_err_t err = ESP_OK;
    int       max_station;

    char file_name[32];

    FILE* file = fopen(STATION_FILE_NAME, "rb");
    if (file == NULL)
        ESP_LOGE(TAG, "Could not open %s", STATION_FILE_NAME);

    fseek(file, 0, SEEK_END);
    max_station = (ftell(file) - 2) / sizeof(stream_t);
    if (fseek(file, clamp(station_num, 0, max_station) * sizeof(stream_t) + 2 * sizeof(uint8_t), SEEK_SET) != 0)
        ESP_LOGE(TAG, "Station file seek error");
    if (fread(&station, sizeof(stream_t), 1, file) != 1)
        ESP_LOGE(TAG, "Station file read error");
    fclose(file);

    sprintf(file_name, "/spiffs/%s.mp3", station.name);
    if (file_exists(file_name) != ESP_OK)
    {
        ESP_LOGE(TAG, "Announcement not found!");
        return (ESP_FAIL);
    }

    ESP_LOGI(TAG, "Annouce station: %s", station.name);
    ESP_LOGI(TAG, "Announce audio file: %s", file_name);
    audio_set_mute(true);
    audio_unlink();
    err = audio_set_uri(file_name);
    ESP_LOGI(TAG, "Audio pipeline set URI %d", err);
    err = audio_relink(spif, evt);
    ESP_LOGI(TAG, "Audio pipeline relink %d", err);
    audio_std_sample_rate();
    ESP_LOGI(TAG, "Standard audio sample rate");
    audio_set_mute(false);

    // wait for playing to be finished
    vTaskDelay(3000 / portTICK_PERIOD_MS); // wait 3 sec

    return err;
};

esp_err_t announce_error(char* err_message, audio_event_iface_handle_t evt)
{

    esp_err_t err = ESP_OK;
    int       volume;
    int       max_station;

    char file_name[32];

    sprintf(file_name, "/spiffs/%s", err_message);
    if (file_exists(file_name) != ESP_OK)
    {
        ESP_LOGE(TAG, "Announcement not found!");
        return (ESP_FAIL);
    }

    // audio_get_vol(&volume);
    ESP_LOGI(TAG, "Annouce station: %s", station.name);
    ESP_LOGI(TAG, "Announce audio file: %s", file_name);
    audio_unlink();
    err = audio_set_uri(file_name);
    ESP_LOGI(TAG, "Audio pipeline set URI %d", err);
    err = audio_relink(spif, evt);
    ESP_LOGI(TAG, "Audio pipeline relink %d", err);
    // audio_set_vol(volume);
    ESP_LOGI(TAG, "Audio set volume OK");

    // wait for playing to be finished
    vTaskDelay(3000 / portTICK_PERIOD_MS); // wait 3 sec

    return err;
};

void app_main(void)
{

    uint8_t station_nr      = 0;
    uint8_t default_channel = 0;
    int     station_add     = 0;
    bool    first_station   = true;
    bool    net_connected   = false;

    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES)
    {
        // NVS partition was truncated and needs to be erased
        // Retry nvs_flash_init
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(esp_netif_init());

    ESP_LOGI(TAG, "[0] Peripherals init");
    esp_periph_config_t     periph_cfg = DEFAULT_ESP_PERIPH_SET_CONFIG();
    esp_periph_set_handle_t set        = esp_periph_set_init(&periph_cfg);

    storage_init(set);
    nvs_init();

    ESP_LOGI(TAG, "[1] Set up audio pipeline");
    audio_init();

    ESP_LOGI(TAG, "[2.2] Set up  event listener");
    audio_event_iface_cfg_t evt_cfg = AUDIO_EVENT_IFACE_DEFAULT_CFG();
    evt_cfg.external_queue_size     = 5; // default is 5
    audio_event_iface_handle_t evt  = audio_event_iface_init(&evt_cfg);

    ESP_LOGI(TAG, "[2.4] Listening event from all elements of pipeline");
    audio_pipeline_set_listener(audio_get_pipeline(), evt);

    ESP_LOGI(TAG, "[3] Start and wait for Wi-Fi network");
    if (internet_connect() == ESP_OK)
        net_connected = true;

    ESP_LOGI(TAG, "[4] Listening event from peripherals");
    audio_event_iface_set_listener(esp_periph_set_get_event_iface(set), evt);

    ESP_LOGI(TAG, "[5] Start audio_pipeline");
    audio_start();

    ESP_LOGI(TAG, "[6] Set mute off; default volume");

    uint8_t player_volume;
    get_default_volume(&player_volume);
    ESP_LOGI(TAG, "Player volume: %d", player_volume);

#ifdef CONFIG_POT_1
#if CONFIG_POT_1
    /* read_pot1() must be called before rot_btn_i2c_init(evt) as read_pot1() blocks
       ADC access, which the ULP needs */
    player_volume = read_pot1();
#endif
#endif

    ESP_LOGI(TAG, "[6.1] Set volume to 0");
    audio_set_vol(0);

    ESP_LOGI(TAG, "[6.2] Unmute");
    audio_set_mute(0);

    get_default_channel(&station_nr);
    default_channel = station_nr;
    ESP_LOGI(TAG, "Read default channel %d", default_channel);

#ifdef CONFIG_POT_0
#if CONFIG_POT_0
    // read_pot0() must be called before rot_btn_i2c_init(evt) as it blocks
    // ADC access, which the ULP needs
    station_nr = read_pot0(); // get the station POT0 will be tuned to
    ESP_LOGI(TAG, "Read channel POT0 %d", station_nr);
#endif
#endif

    ESP_LOGI(TAG, "[8.1] Initialize i2c keys");
    rot_btn_i2c_init(evt);

    ESP_LOGI(TAG, "[8.1] Initialize IR remote control");
    ir_init(evt);

    audio_event_iface_msg_t msg;

    if (net_connected)
    {
        ESP_LOGI(TAG, "[5] Start web server");
        TaskHandle_t xHandle_web_server;
        xTaskCreate(&web_server_task, "web_server_task", 4096, NULL, ESP_TASK_PRIO_MIN + 1, &xHandle_web_server);
        ESP_LOGI(TAG, "Started web server task with priority %d", uxTaskPriorityGet(xHandle_web_server));

        ESP_LOGI(TAG, "Main task priority was %d", uxTaskPriorityGet(xHandle_web_server));
    }

    while (1)
    {
        esp_err_t ret = audio_event_iface_listen(evt, &msg, portMAX_DELAY);
        if (ret != ESP_OK)
        {
            ESP_LOGE(TAG, "[ * ] Event interface error : %d", ret);
            continue;
        }
        ESP_LOGI(TAG, "Event type %x, sub event %x", msg.source_type, (int) msg.data);
        ESP_LOGI(TAG, "Data %x", (int) msg.data >> 3);

        if (first_station)
        {
            audio_set_vol(player_volume);
            if (!net_connected)
            {
                ESP_LOGI(TAG, "Announce connect error");
                announce_error(NO_NETWORK, evt);
                // Wait forever (WiFi provisioning runs in an other task)
                for (;;)
                    vTaskDelay(20 / portTICK_PERIOD_MS);
            }

            ESP_LOGI(TAG, "Tune to first station (nr. %d)", station_nr);
            first_station = false;

            ESP_LOGI(TAG, "[ * ] Volume set to %d %%", player_volume);
            audio_set_vol(player_volume);
            ESP_LOGI(TAG, "[ * ] Unmute");
            audio_set_mute(0);

            announce_station(station_nr, evt);
            change_station(station_nr, evt);
            continue;
        }

        if (msg.source_type == AUDIO_ELEMENT_TYPE_ELEMENT && msg.cmd == AEL_MSG_CMD_REPORT_MUSIC_INFO)
        {
            handle_audio_info_event();
            continue;
        }

        if (msg.source_type == AUDIO_ELEMENT_TYPE_ELEMENT && msg.cmd == AEL_MSG_CMD_REPORT_STATUS &&
            (((int) msg.data == AEL_STATUS_STATE_STOPPED) || ((int) msg.data == AEL_STATUS_STATE_FINISHED)))
        {

            ESP_LOGI(TAG, "Audio event: stream interruption");
            change_station(station_nr, evt);
            continue;
        }

        if (msg.cmd == AUDIO_EVENT_IR_RMT)
        {
            ESP_LOGI(TAG, "Received audio IR event");
            ESP_LOGI(TAG, "Remote key pressed: %X", (int) msg.data);

            switch ((int) msg.data)
            {
                case IR_BTN_ID_VOL_UP:
                    ESP_LOGI(TAG, "[ * ] [Vol+] touch tap event");
                    player_volume = (player_volume <= 95) ? (player_volume + 5) : 100;
                    audio_set_vol(player_volume);
                    ESP_LOGI(TAG, "[ * ] Volume set to %d %%", player_volume);
                    break;
                case IR_BTN_ID_VOL_DOWN:
                    ESP_LOGI(TAG, "[ * ] [Vol-] touch tap event");
                    player_volume = (player_volume >= 5) ? (player_volume - 5) : 0;
                    audio_set_vol(player_volume);
                    ESP_LOGI(TAG, "[ * ] Volume set to %d %%", player_volume);
                    break;
                case IR_BTN_ID_NEXT:
                    station_nr++;
                    if (station_nr >= CONFIG_NUM_STATIONS)
                        station_nr = 0;
                    announce_station(station_nr, evt);
                    change_station(station_nr, evt);
                    station_add = 0;
                    break;
                case IR_BTN_ID_PREVIOUS:
                    station_nr--;
                    if (station_nr < 0)
                        station_nr = CONFIG_NUM_STATIONS - 1;
                    announce_station(station_nr, evt);
                    change_station(station_nr, evt);
                    station_add = 0;
                    break;
                case IR_BTN_ID_MUTE:
                    audio_toggle_mute();
                    break;
                case IR_BTN_ID_CH_0:
                    if (station_add > 0)
                    {
                        announce_station(9, evt);
                        change_station(9, evt);
                        station_add = 0;
                    }
                    break;
                case IR_BTN_ID_CH_1:
                    announce_station(station_add, evt);
                    change_station(station_add, evt);
                    station_add = 0;
                    break;
                case IR_BTN_ID_CH_2:
                    announce_station(station_add + 1, evt);
                    change_station(station_add + 1, evt);
                    station_nr  = station_add + 1;
                    station_add = 0;
                    break;
                case IR_BTN_ID_CH_3:
                    announce_station(station_add + 2, evt);
                    change_station(station_add + 2, evt);
                    station_nr  = station_add + 2;
                    station_add = 0;
                    break;
                case IR_BTN_ID_CH_4:
                    announce_station(station_add + 3, evt);
                    change_station(station_add + 3, evt);
                    station_nr  = station_add + 3;
                    station_add = 0;
                    break;
                case IR_BTN_ID_CH_5:
                    announce_station(station_add + 4, evt);
                    change_station(station_add + 4, evt);
                    station_nr  = station_add + 4;
                    station_add = 0;
                    break;
                case IR_BTN_ID_CH_6:
                    announce_station(station_add + 5, evt);
                    change_station(station_add + 5, evt);
                    station_nr  = station_add + 5;
                    station_add = 0;
                    break;
                case IR_BTN_ID_CH_7:
                    announce_station(6, evt);
                    change_station(6, evt);
                    station_nr  = station_add + 6;
                    station_add = 0;
                    break;
                case IR_BTN_ID_CH_8:
                    announce_station(7, evt);
                    change_station(7, evt);
                    station_add = 0;
                    break;
                case IR_BTN_ID_CH_9:
                    announce_station(8, evt);
                    change_station(8, evt);
                    station_add = 0;
                    break;
                case IR_BTN_ID_CH_10P:
                    station_add = 10;
                    ESP_LOGI(TAG, "Station + 10");
                    break;

#ifdef HAS_I2S_MUX
                case IR_BTN_ID_TOGGLE_I2S_SOURCE:
                    audio_toggle_codec_input();
                    ESP_LOGI(TAG, "Toggle codec source ESP32S3 / external");
                    break;
#endif
            }
        }

        if (msg.cmd == AUDIO_EVENT_ROT_BTN)
        {
            ESP_LOGI(TAG, "Received rot btn event");
            ESP_LOGI(TAG, "I2C error = %x", ((int) msg.data >> 27));

            if (((int) msg.data & 0x07) == 0x01)
            {
                ESP_LOGI(TAG, "[ * ] [Vol+] touch tap event");
                player_volume = (player_volume <= 95) ? (player_volume + 5) : 100;
                audio_set_vol(player_volume);
                ESP_LOGI(TAG, "[ * ] Volume set to %d %%", player_volume);
            }

            else if (((int) msg.data & 0x07) == 0x02)
            {
                ESP_LOGI(TAG, "[ * ] [Vol-] touch tap event");
                player_volume = (player_volume >= 5) ? (player_volume - 5) : 0;
                audio_set_vol(player_volume);
                ESP_LOGI(TAG, "[ * ] Volume set to %d %%", player_volume);
            }

            else if (((int) msg.data & 0x07) == 0x05)
            { // pot0 event

                if (station_nr != ((int) msg.data >> 3))
                {
                    station_nr = (int) msg.data >> 3;
                    ESP_LOGI(TAG, "About to tune to station nr. %d", station_nr);
                    station_nr = clamp(station_nr, 0, CONFIG_NUM_STATIONS - 1);

                    announce_station(station_nr, evt);
                    change_station(station_nr, evt);
                }
            }

            else if (((int) msg.data & 0x07) == 0x03)
            { // button pressed
                ESP_LOGI(TAG, "Pressed a push button %x", (int) msg.data >> 3);
                switch (((int) msg.data >> 3) & 0xffff)
                {

                    case BTN_ID_NEXT:
                        ESP_LOGI(TAG, "Next channel");
                        station_nr++;
                        if (station_nr >= CONFIG_NUM_STATIONS)
                            station_nr = 0;

                        announce_station(station_nr, evt);
                        change_station(station_nr, evt);
                        break;

                    case BTN_ID_PREVIOUS:
                        ESP_LOGI(TAG, "Previous channel");
                        station_nr--;
                        if (station_nr < 0)
                            station_nr = CONFIG_NUM_STATIONS - 1;

                        announce_station(station_nr, evt);
                        change_station(station_nr, evt);
                        break;

                    case BTN_ID_MUTE:
                        audio_toggle_mute();
                        break;

#ifdef HAS_I2S_MUX
                    case BTN_ID_TOGGLE_I2S_SOURCE:
                        audio_toggle_codec_input();
                        ESP_LOGI(TAG, "Toggle codec source ESP32S3 / external");
                        break;
#endif
                }
            }
        }
    }

    ESP_LOGI(TAG, "[8] Stop audio_pipeline");
    audio_stop();
    audio_terminate();

    /* Stop all peripherals before removing the listener */
    esp_periph_set_stop_all(set);
    audio_event_iface_remove_listener(esp_periph_set_get_event_iface(set), evt);
    audio_event_iface_destroy(evt);
    esp_periph_set_destroy(set);

    ESP_LOGE(TAG, "[9] Restart ESP, never should happen");
    esp_restart(); // Never should get to here
}
