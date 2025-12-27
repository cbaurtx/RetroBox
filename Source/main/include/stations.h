/**
 * @file stations.h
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

#ifndef STATIONS_H
#define STATIONS_H

#include <esp_err.h>
#include <stdint.h>
#include "audio.h"

#define STATION_FILE_NAME "/spiffs/stations"

int clamp(int value, int min_num, int max_num);

int num_stations(void);

esp_err_t get_station(stream_t *station, unsigned int num);

esp_err_t scan_get_start(void);

esp_err_t scan_get_finish(void);

esp_err_t get_next_station(stream_t *station);

esp_err_t scan_set_start(void);

esp_err_t scan_set_finish(void);

esp_err_t set_next_station(stream_t *station);

esp_err_t set_default_channel (uint8_t channel);

esp_err_t set_default_volume (uint8_t volume);

esp_err_t get_default_channel (uint8_t *channel);

esp_err_t get_default_volume (uint8_t *volume);

#endif
