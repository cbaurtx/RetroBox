/**
 * @file createIRcodes.c
 * @version 0.9
 * @author  Cbaurtx
 * @date    29.12.2024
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

const uint32_t ir_codes[] = {
    0xf70808f7, // IR remote address f708 non-extended
    0x0043f50a, // Mute
    0x0000f40b, // Power
    0x0100ff00, // 0
    0x0101fe01, // 1
    0x0102fd02, // 2
    0x0103fc03, // 3
    0x0104fb04, // 4
    0x0105fa05, // 5
    0x0106f906, // 6
    0x0107f807, // 7
    0x0108f708, // 8
    0x0109f609, // 9
    0x010aE817, // -/--
    0x0000e21d, // back
    0x0000ea15, // left arrow
    0x0010ed12, // up arrow
    0x0000eb14, // right arrow
    0x0020ec13, // down arrow
    0x0000e11e, // select
    0x0000f10e, // play
    0x0000e31c, // stop
    0x0001be41, // volume +
    0x0002bd42, // volume -
    0x0000ef10, // store
    0x0000b04f, // recall
    0x0000ee11, // browse
    0x0000e718  // mode
    };

size_t written;

FILE *file = fopen(IR_CODES_FILE_NAME, "wb");
    if (file == NULL) {
        perror("Failed to open file");
        return -1;
    }

    written = fwrite(ir_codes, sizeof(ir_codes), 1, file);

    fclose(file);
    if (written != 1) {
        perror("Failed to write struct to file");
        return -1;
    }
    return 0;
}
