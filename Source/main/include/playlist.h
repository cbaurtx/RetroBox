/**
 * @file playlist.h
 * @version 0.9
 * @author  Cbaurtx
 * @date    03.10.2024
 * @copyright MIT License
 * @brief Include file of playlist.c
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
 * functions to fetch playlists from http server and to parse playlists
 */


#ifndef PLAYLIST_H
#define PLAYLIST_H

#include "esp_err.h"
#include "audio.h"
#include <stdbool.h>

// enum audio_formats { aac, flc, mp3, ogg, m3u, pls, ext };
// enum stream_types { http, https, spiffs };

#define MAX_URI_LEN 128

// typedef struct stream_t {
//  char name[16];
//  char title[16];
//  char uri[MAX_NUM_URIS][MAX_URI_LEN];
//  enum stream_types stream_type;
//  enum audio_formats audio_format;
// } stream_t;

esp_err_t playlist_fetch(char *url, char *response_buffer, int response_buffer_size);

esp_err_t pls_get_uris(char *pls, stream_t *station);
esp_err_t m3u_get_uris(char *pls, stream_t *station);
esp_err_t auto_get_uris(char *pls, stream_t *station);
bool is_pls(char* buffer);
int get_num_sations(void);

#endif
