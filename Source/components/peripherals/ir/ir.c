/**
 * @file ir.c
 * @version 0.9
 * @author  Cbaurtx
 * @date    28.12.2024
 * @copyright MIT License
 * @brief
 *
 * LICENSE
 * This file is part of retrobox.
 *
 * retrobox is free software: you can redistribute it and/or modify it
 * under the terms of the MIT License. Check file LICENSE for details
 *
 * retrobox is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE.
 *
 * DESCRIPTION
 * ESP32-S3 ir remote control functions.
 * Adapted from Espressif ir nec transceiver example.
 */

#include <stddef.h>

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "esp_err.h"
#include "esp_log.h"
#include "esp_task.h"

#include "audio_element.h"
#include "audio_event_iface.h"
#include "audio_pipeline.h"
#include "esp_event.h"

#include "driver/rmt_rx.h"
#include "ir.h"
#include "sdkconfig.h"

#define IR_RESOLUTION_HZ 1000000 // 1MHz resolution, 1 tick = 1us
#define IR_NEC_DECODE_MARGIN 200 // Tolerance for parsing RMT symbols into bit stream

/**
 * @brief NEC timing spec
 */
#define NEC_LEADING_CODE_DURATION_0 9000
#define NEC_LEADING_CODE_DURATION_1 4500
#define NEC_PAYLOAD_ZERO_DURATION_0 560
#define NEC_PAYLOAD_ZERO_DURATION_1 560
#define NEC_PAYLOAD_ONE_DURATION_0 560
#define NEC_PAYLOAD_ONE_DURATION_1 1690
#define NEC_REPEAT_CODE_DURATION_0 9000
#define NEC_REPEAT_CODE_DURATION_1 2250

const uint16_t ir_evt_codes[] = {
    IR_BTN_ID_MUTE,       // Mute
    IR_BTN_ID_TOGGLE_I2S_SOURCE, // Toggle I2S source
    IR_BTN_ID_PWR,        // Power
    IR_BTN_ID_CH_0,       // 0
    IR_BTN_ID_CH_1,       // 1
    IR_BTN_ID_CH_2,       // 2
    IR_BTN_ID_CH_3,       // 3
    IR_BTN_ID_CH_4,       // 4
    IR_BTN_ID_CH_5,       // 5
    IR_BTN_ID_CH_6,       // 6
    IR_BTN_ID_CH_7,       // 7
    IR_BTN_ID_CH_8,       // 8
    IR_BTN_ID_CH_9,       // 9
    IR_BTN_ID_CH_10P,     // +10
    IR_BTN_ID_LFT_ARROW,  // left arrow
    IR_BTN_ID_UP_ARROW,   // up arrow
    IR_BTN_ID_RGHT_ARROW, // right arrow
    IR_BTN_ID_DOWN_ARROW, // down arrow
    IR_BTN_ID_OK,         // OK
    IR_BTN_ID_VOL_UP,     // volume +
    IR_BTN_ID_VOL_DOWN,   // volume -
    IR_BTN_ID_NEXT,       // channel +
    IR_BTN_ID_PREVIOUS,   // channel -
};

const size_t ir_evt_codes_len = sizeof(ir_evt_codes) / sizeof(ir_evt_codes[0]);

static const char* TAG = "ir.c";
FILE*              ir_codes_file;

/**
 * @brief Saving NEC decode results
 */
static uint16_t s_nec_code_address;
static uint16_t s_nec_code_command;

/* shared with IR task */
static TaskHandle_t volatile recv_task;
static uint32_t volatile ir_code;
static audio_event_iface_msg_t    msg;
static audio_event_iface_handle_t evt_iface;

static esp_err_t event_on_cmd(audio_event_iface_msg_t* msg, void* context)
{
    ESP_LOGI(TAG, "receive evt msg cmd = %d, source addr = %x, type = %d", msg->cmd,
             (int) msg->source, msg->source_type);
    if (msg->cmd == 9)
    {
        return ESP_FAIL;
    }
    return ESP_OK;
}

/**
 * @brief Check whether a duration is within expected range
 */
static inline bool nec_check_in_range(uint32_t signal_duration, uint32_t spec_duration)
{
    return (signal_duration < (spec_duration + IR_NEC_DECODE_MARGIN)) &&
           (signal_duration > (spec_duration - IR_NEC_DECODE_MARGIN));
}

/**
 * @brief Check whether a RMT symbol represents NEC logic zero
 */
static bool nec_parse_logic0(rmt_symbol_word_t* rmt_nec_symbols)
{
    return nec_check_in_range(rmt_nec_symbols->duration0, NEC_PAYLOAD_ZERO_DURATION_0) &&
           nec_check_in_range(rmt_nec_symbols->duration1, NEC_PAYLOAD_ZERO_DURATION_1);
}

/**
 * @brief Check whether a RMT symbol represents NEC logic one
 */
static bool nec_parse_logic1(rmt_symbol_word_t* rmt_nec_symbols)
{
    return nec_check_in_range(rmt_nec_symbols->duration0, NEC_PAYLOAD_ONE_DURATION_0) &&
           nec_check_in_range(rmt_nec_symbols->duration1, NEC_PAYLOAD_ONE_DURATION_1);
}

/**
 * @brief Decode RMT symbols into NEC address and command
 */
static bool nec_parse_frame(rmt_symbol_word_t* rmt_nec_symbols)
{
    rmt_symbol_word_t* cur     = rmt_nec_symbols;
    uint16_t           address = 0;
    uint16_t           command = 0;
    bool valid_leading_code    = nec_check_in_range(cur->duration0, NEC_LEADING_CODE_DURATION_0) &&
                              nec_check_in_range(cur->duration1, NEC_LEADING_CODE_DURATION_1);
    if (!valid_leading_code)
    {
        return false;
    }
    cur++;
    for (int i = 0; i < 16; i++)
    {
        if (nec_parse_logic1(cur))
        {
            address |= 1 << i;
        }
        else if (nec_parse_logic0(cur))
        {
            address &= ~(1 << i);
        }
        else
        {
            return false;
        }
        cur++;
    }
    for (int i = 0; i < 16; i++)
    {
        if (nec_parse_logic1(cur))
        {
            command |= 1 << i;
        }
        else if (nec_parse_logic0(cur))
        {
            command &= ~(1 << i);
        }
        else
        {
            return false;
        }
        cur++;
    }
    // save address and command to global variable
    s_nec_code_address = address;
    s_nec_code_command = command;
    return true;
}

/**
 * @brief Check whether the RMT symbols represent NEC repeat code
 */
static bool nec_parse_frame_repeat(rmt_symbol_word_t* rmt_nec_symbols)
{
    return nec_check_in_range(rmt_nec_symbols->duration0, NEC_REPEAT_CODE_DURATION_0) &&
           nec_check_in_range(rmt_nec_symbols->duration1, NEC_REPEAT_CODE_DURATION_1);
}

/**
 * @brief Decode RMT symbols into NEC scan code
 */
static int parse_nec_frame(rmt_symbol_word_t* rmt_nec_symbols, size_t symbol_num)
{

    int frame_type = IR_FRAME_UNKNOWN;

    ESP_LOGD(TAG, "Received NEC frame");
    switch (symbol_num)
    {
        case 34: // NEC normal frame
            if (nec_parse_frame(rmt_nec_symbols))
            {
                ESP_LOGI(TAG, "IR remote address=%04X, Command=%04X", s_nec_code_address,
                         s_nec_code_command);
                frame_type = IR_FRAME_NORMAL;
            }
            break;
        case 2: // NEC repeat frame
            if (nec_parse_frame_repeat(rmt_nec_symbols))
            {
                ESP_LOGD(TAG, "IR remote address=%04X, Command=%04X, repeat", s_nec_code_address,
                         s_nec_code_command);
                frame_type = IR_FRAME_REPEAT;
            }
            break;
        default:
            ESP_LOGD(TAG, "IR remote: unknown NEC frame");
            frame_type = IR_FRAME_UNKNOWN;
            break;
    }
    return frame_type;
}

static bool IRAM_ATTR rmt_rx_done_callback(rmt_channel_handle_t            channel,
                                           const rmt_rx_done_event_data_t* edata, void* user_data)
{
    BaseType_t    high_task_wakeup = pdFALSE;
    QueueHandle_t receive_queue    = (QueueHandle_t) user_data;
    // send the received RMT symbols to the parser task
    xQueueSendFromISR(receive_queue, edata, &high_task_wakeup);
    return high_task_wakeup == pdTRUE;
}

esp_err_t ir_code_to_event(uint16_t address, uint16_t cmd, uint16_t* evt_data)
{

    uint32_t ir_address;
    uint16_t ir_code;
    int      count_codes = 0;

    ir_codes_file = fopen(IR_CODES_FILE_NAME, "rb");
    if (ir_codes_file == NULL)
    {
        ESP_LOGE(TAG, "Could not open IR codes file %s", IR_CODES_FILE_NAME);
        return ESP_FAIL;
    };
    if (fread(&ir_address, sizeof(ir_address), 1, ir_codes_file) <= 0)
    {
        ESP_LOGE(TAG, "IR codes file read error");
        fclose(ir_codes_file);
        return ESP_FAIL;
    };
    ESP_LOGD(TAG, "IR codes file read address %lX", ir_address);
    if ((ir_address & 0x0000ffff) != address)
    {
        ESP_LOGW(TAG, "Address mismatch %lX:%X", ir_address, address);
        fclose(ir_codes_file);
        return ESP_FAIL;
    };
    while ((fread(&ir_code, sizeof(ir_code), 1, ir_codes_file) > 0) &&
           (count_codes < (sizeof(ir_evt_codes) / sizeof(ir_evt_codes[0]))))
    {
        if (ir_code == cmd)
        {
            *evt_data = ir_evt_codes[count_codes];
            fclose(ir_codes_file);
            ESP_LOGI(TAG, "IR event %04x", *evt_data);
            return ESP_OK;
        };
        count_codes++;
    };
    fclose(ir_codes_file);
    return ESP_FAIL;
}

/* ir task */
void ir_decode(void* pvParameter)
{
    // save the received RMT symbols
    rmt_symbol_word_t raw_symbols[64]; // 64 symbols should be sufficient for a
                                       // standard NEC frame
    rmt_rx_done_event_data_t rx_data;
    uint16_t                 evt_data;

    ESP_LOGI(TAG, "create RMT RX channel");
    rmt_rx_channel_config_t rx_channel_cfg = {
        .clk_src           = RMT_CLK_SRC_DEFAULT,
        .resolution_hz     = IR_RESOLUTION_HZ,
        .mem_block_symbols = 64, // amount of RMT symbols that the channel can store at a time
        .gpio_num          = CONFIG_IR_RX_GPIO_NUM,
    };
    rmt_channel_handle_t rx_channel = NULL;
    ESP_ERROR_CHECK(rmt_new_rx_channel(&rx_channel_cfg, &rx_channel));

    ESP_LOGI(TAG, "register RX done callback");
    QueueHandle_t receive_queue = xQueueCreate(1, sizeof(rmt_rx_done_event_data_t));
    assert(receive_queue);
    rmt_rx_event_callbacks_t cbs = {
        .on_recv_done = rmt_rx_done_callback,
    };
    ESP_ERROR_CHECK(rmt_rx_register_event_callbacks(rx_channel, &cbs, receive_queue));

    // the following timing requirement is based on NEC protocol
    rmt_receive_config_t receive_config = {
        .signal_range_min_ns = 1250,     // the shortest duration for NEC signal is 560us, 1250ns <
                                         // 560us, valid signal won't be treated as noise
        .signal_range_max_ns = 12000000, // the longest duration for NEC signal is 9000us,
                                         // 12000000ns > 9000us, the receive won't stop early
    };

    // enable rx
    ESP_ERROR_CHECK(rmt_enable(rx_channel));
    ESP_LOGI(TAG, "IR reception enabled");

    // ready to receive
    ESP_ERROR_CHECK(rmt_receive(rx_channel, raw_symbols, sizeof(raw_symbols), &receive_config));

    for (;;)
    {
        // wait for RX done signal
        if (xQueueReceive(receive_queue, &rx_data, portMAX_DELAY) == pdPASS)
        {
            ESP_LOGD(TAG, "Received IR event");
            // parse the receive symbols and trigger audio event
            if (parse_nec_frame(rx_data.received_symbols, rx_data.num_symbols) == IR_FRAME_NORMAL)
            {
                if (ir_code_to_event(s_nec_code_address, s_nec_code_command, &evt_data) == ESP_OK)
                { // only own remote
                    // emmit event
                    ESP_LOGI(TAG, "Audio event msg data %X", evt_data);
                    msg.data = (void*) evt_data;
                    audio_event_iface_cmd(evt_iface, &msg);
                }
            };
            // start to receive again
            ESP_ERROR_CHECK(
                rmt_receive(rx_channel, raw_symbols, sizeof(raw_symbols), &receive_config));
        }
        else
        {
            // timeout (we never should get here
            ESP_LOGE(TAG, "IR timeout");
        }
    }
}

esp_err_t ir_init(audio_event_iface_handle_t ir_evt)
{

    /* define adf events (internal queue) for ir */
    audio_event_iface_cfg_t evt_cfg = AUDIO_EVENT_IFACE_DEFAULT_CFG();
    evt_cfg.context                 = &evt_iface;
    evt_cfg.on_cmd                  = event_on_cmd;
    evt_cfg.internal_queue_size     = 10;
    evt_cfg.external_queue_size     = 10;
    evt_cfg.queue_set_size          = 10;
    evt_iface                       = audio_event_iface_init(&evt_cfg);
    audio_event_iface_set_msg_listener(evt_iface, ir_evt);

    msg.source_type = (0x01 << 20) + 19; // Replace with appropriate source type
    msg.source      = NULL;              // Replace with your source, e.g., a handle or pointer
    msg.cmd         = AUDIO_EVENT_IR_RMT;
    msg.data_len    = 0;
    ESP_LOGI(TAG, "Custom audio event initialized");

    // start rx task
    TaskHandle_t xHandle_ir;
    xTaskCreate(ir_decode, "ir_decode",
                // configMINIMAL_STACK_SIZE,
                8192, NULL, ESP_TASK_PRIO_MIN + 1, &xHandle_ir);
    ESP_LOGI(TAG, "Created irtask with priority %d", uxTaskPriorityGet(xHandle_ir));
    return ESP_OK;
}
