/**
 * @file createIRcodes4.c
 * @version 0.9
 * @author  Cbaurtx
 * @date    08.02.2025
 * @copyright MIT License
 * @brief header listing of straming URLs (later to be replaced by NVS)
 *
 * LICENSE
 * This file is part of Retrobox.
 *
 * Retrobox is free software: you can redistribute it and/or modify it
 * under the terms of the MIT License. Check file LICENSE for details
 *
 * Retrobox is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE.
 *
 * DESCRIPTION
 * Create binary file with IR remote codes and ESP audio event codes
 * Remote control: universal remote
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>

#define IR_CODES_FILE_NAME "ir"


uint32_t little_to_big(uint32_t value) {
    return ((value & 0xFF000000) >> 24) | // Move byte 3 to byte 0
           ((value & 0x00FF0000) >> 8)  | // Move byte 2 to byte 1
           ((value & 0x0000FF00) << 8)  | // Move byte 1 to byte 2
           ((value & 0x000000FF) << 24);  // Move byte 0 to byte 3
}


int main(void) {

// Programmable IR remote

const uint32_t ir_address = 0x01FEFE01;      // Universal remote

const uint16_t ir_codes[] = {
    0xBE41, // Mute
    0xB34C, // Toggle I2S source
    0xBF40, // Power
    0xFE01, // 0
    0xB14E, // 1
    0xF20D, // 2
    0xF30C, // 3
    0xB54A, // 4
    0xF609, // 5
    0xF708, // 6
    0xB946, // 7
    0xFA05, // 8
    0xFB04, // 9
    0xFF00, // +10 (timer symbol on remote)
    0xAE51, // left arrow
    0xE916, // up arrow
    0xAF50, // right arrow
    0xE51A, // down arrow
    0xEC13, // OK
    0xE718, // volume +
    0xEF10, // volume -
    0xB04F, // channel +
    0xB44B  // channel -
    };

size_t written;

FILE *file = fopen(IR_CODES_FILE_NAME, "wb");
    if (file == NULL) {
        perror("Failed to open file");
        return -1;
    }
    written = fwrite(&ir_address, sizeof(ir_address), 1, file);
    written &= fwrite(ir_codes, sizeof(ir_codes), 1, file);

    fclose(file);
    if (written != 1) {
        perror("Failed to write struct to file");
        return -1;
    }
    return 0;
}
