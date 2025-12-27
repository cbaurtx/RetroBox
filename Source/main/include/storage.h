/**
 * @file storage.h
 * @version 0.9
 * @author  Cbaurtx
 * @date    05.10.2024
 * @copyright MIT License
 * @brief Include file of storage.c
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
 * ESP32-S3 audio function to play http and spiffs streams.
 */


#ifndef STORAGE_H
#define STORAGE_H

#include "esp_peripherals.h"


esp_err_t nvs_init(void);

void storage_init(esp_periph_handle_t set);

int file_exists(char *path);

int storage_list(void);

#endif
