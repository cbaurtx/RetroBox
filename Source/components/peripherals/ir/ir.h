/**
 * @file ir.h
 * @version 0.9
 * @author  Cbaurtx
 * @date    21.04.2025
 * @copyright MIT License
 * @brief Include file of ir.c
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
 */

#ifndef IR_H
#define IR_H

#include <esp_err.h>
#include <stdbool.h>
#include <stddef.h>

#include "audio_common.h"
#include "audio_event_iface.h"

#define IR_CODES_FILE_NAME "/spiffs/ir"
#define IR_FRAME_REPEAT 2
#define IR_FRAME_NORMAL 1
#define IR_FRAME_UNKNOWN -1

#define IR_BTN_ID_PWR 0x00
#define IR_BTN_ID_NEXT 0x10
#define IR_BTN_ID_PREVIOUS 0x20
#define IR_BTN_ID_MUTE 0x43
#define IR_BTN_ID_TOGGLE_I2S_SOURCE  0x44
#define IR_BTN_ID_VOL_UP 0x01
#define IR_BTN_ID_VOL_DOWN 0x02
#define IR_BTN_ID_CH_0 0x100
#define IR_BTN_ID_CH_1 0x101
#define IR_BTN_ID_CH_2 0x102
#define IR_BTN_ID_CH_3 0x103
#define IR_BTN_ID_CH_4 0x104
#define IR_BTN_ID_CH_5 0x105
#define IR_BTN_ID_CH_6 0x106
#define IR_BTN_ID_CH_7 0x107
#define IR_BTN_ID_CH_8 0x108
#define IR_BTN_ID_CH_9 0x109
#define IR_BTN_ID_CH_10P 0x10A
#define IR_BTN_ID_LFT_ARROW 0x00
#define IR_BTN_ID_RGHT_ARROW 0x00
#define IR_BTN_ID_UP_ARROW 0x00
#define IR_BTN_ID_DOWN_ARROW 0x00
#define IR_BTN_ID_OK 0x00

extern const uint16_t ir_evt_codes[];
extern const size_t   ir_evt_codes_len;

typedef enum
{
    AUDIO_EVENT_IR_RMT = 0x100014, // Make sure, that this ID does not clash with existing IDs
} ir_audio_event_t;

esp_err_t ir_init(audio_event_iface_handle_t ir_evt);

#endif
