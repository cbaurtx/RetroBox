/**
 * @file createIRcodes5.c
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
 * Remote control: DUAL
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

// Programmable IR remote, codes for DUAL

const uint32_t ir_address = 0x02FDFD02;

const uint16_t ir_codes[] = {
    0xFD02, // Mute
    0xAF50, // Toggle I2S source
    0xE21D, // Power
    0xE41B, // 0
    0xF10E, // 1
    0xF00F, // 2
    0xF30C, // 3
    0xED12, // 4
    0xEC13, // 5
    0xEF10, // 6
    0xE916, // 7
    0xE817, // 8
    0xEB14, // 9
    0xE718, // +10 (timer symbol on remote)
    0xF50A, // left arrow
    0xF609, // up arrow
    0xF708, // right arrow
    0xFE01, // down arrow
    0xF40B, // OK
    0xFA05, // volume +
    0xF807, // volume -
    0xFF00, // channel +
    0xFC03  // channel -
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
