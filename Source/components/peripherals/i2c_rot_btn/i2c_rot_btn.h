/**
 * @file i2c_rot_btn.h
 * @version 0.9
 * @author  Cbaurtx
 * @date    29.06.2024
 * @copyright MIT License
 * @brief Include file of i2c_rot_btn ESP32-S3 component
 *
 * LICENSE
 * This file is part of i2c_rot_btn.
 *
 * i2c_rot_btn is free software: you can redistribute it and/or modify it
 * under the terms of the MIT License. Check file LICENSE for details
 *
 * i2c_rot_btn is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE.
 *
 * DESCRIPTION
 * ESP32-S3 component to read a rotary encoder and 14 buttons.
 */


#ifndef I2C_ROT_BTN_H
#define I2C_ROT_BTN_H

#include "esp_err.h"
#include "sdkconfig.h"

// #ifdef __RISCV__
// #pragma message "not Xtensa, skip include ADF headers"
// #else
  #include "audio_common.h"
  #include "audio_event_iface.h"
// #endif

/* adf events */
#define PERIPHERAL_ID_ROT_BTN 0x100012
typedef enum {
    AUDIO_EVENT_ROT_BTN = 0x100012,  // Make sure that this ID does not clash with existing IDs
} rot_btn_audio_event_t;

/* define key codes */
#define BTN_ID_NEXT 0x10
#define BTN_ID_PREVIOUS 0x20
#define BTN_ID_MUTE 0x08
#define BTN_ID_TOGGLE_I2S_SOURCE  0x04


// Caution! This must match the definitions in riscv_main.c
typedef enum peripheral_id_rot_btn {
    I2C_BTN_STATE_IDLE,             // 0: idle
    I2C_ROT_STATE_UP,               // 1: rotary encoder up
    I2C_ROT_STATE_DOWN,             // 2: rotary encoder down
    I2C_BTN_STATE_PRESSED,          // 3: button pressed
    I2C_BTN_STATE_RELEASED,         // 4: button released
    POT1_VAL_CHANGED,               // 5: potiometer 1 value changed
    POT2_VAL_CHANGED                // 6: potiometer 2 value changed
} i2c_rot_btn_state_t;

/* Shared variables with RiscV are of type uint32_t */
// #define I2C_BTN_STATE_IDLE     0
// #define I2C_ROT_STATE_UP       1
// #define I2C_ROT_STATE_DOWN     2
// #define I2C_BTN_STATE_PRESSED  3
// #define I2C_BTN_STATE_RELEASED 4

void rot_btn_i2c_init(audio_event_iface_handle_t rot_btn_evt);

void rot_btn_i2c_destroy(void);

int read_pot0(void);


int read_pot1(void);


#ifdef CONFIG_I2C_DEBUG
void ulp_log_var(void);
#endif

// esp_err_t rot_btn_i2c_read(uint32_t *key_code_p, int timeout);

#endif
