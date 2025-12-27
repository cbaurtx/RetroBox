/**
 * @file playlist.c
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

#include "esp_err.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
// #include "nvs_flash.h"
// #include <stdio.h>
#include <string.h>

#include "esp_http_client.h"
// #include "freertos/FreeRTOS.h"
// #include "freertos/task.h"

#include "audio.h"
#include "playlist.h"
#include <stdio.h>

#define NO_NETWORK "no_network.mp3"

static const char *TAG = "playlist.c";

/* Similar to strncpy, but stop copying when reaching \0, \n or \r
 * */
char *line_ncpy(char *dest, const char *src, size_t n) {
  char *d = dest;
  const char *s = src;

  while ((n > 0) && (*s != '\0') && (*s != '\n') && (*s != '\r')) {
    n--;
    *d++ = *s++;
  }
  while (n > 0) {
    n--;
    *d++ = '\0';
  }
  return dest;
}

/* advance pointer directly behind any end of line (platform agnostic), at
 * the end of the string EOS position the pointer on EOL. If the line end
 * is \n\n the pointeris placed behind the 2nd \n, This is acceptable, here
 */
char *next_line(char *text) {
  char *text_p;

  text_p = strpbrk(text, "\r\n"); // search for \r or \n
  if (text_p == NULL) {           // no line end found
    text_p = text;
    while (*text_p != '\0')
      text_p++;
    return text_p;
  }

  text_p++;
  if (*text_p != '\n') // we do not have \r\n as line end
    return text_p;
  text_p++; // \r\n line end
  return text_p;
};

/* advance pointer directly behind the line, if it is empty
 */
char *skip_empty_lines(char *text) {
  char *text_p;

  text_p = text;
  while (((*text_p == '\n') || (*text_p == '\r')) && (*text_p != '\0'))
    text_p++;

  return text_p;
};

esp_err_t _http_event_handler(esp_http_client_event_t *evt) {
  static int buffer_fill = 0;
  esp_err_t err = ESP_OK;
  typedef struct {
    char *buffer;
    int size;
  } response;

  response *response_p;
  response_p = evt->user_data;
  response_p->size = ((response *)evt->user_data)->size;
  ESP_LOGD(TAG, "Response buffer size: %d", response_p->size);

  switch (evt->event_id) {
  case HTTP_EVENT_ERROR:
    ESP_LOGE(TAG, "HTTP_EVENT_ERROR");
    err = ESP_ERR_HTTP_CONNECT;
    break;
  case HTTP_EVENT_ON_CONNECTED:
    ESP_LOGI(TAG, "HTTP_EVENT_ON_CONNECTED");
    buffer_fill = 0;
    break;
  case HTTP_EVENT_HEADER_SENT:
    ESP_LOGI(TAG, "HTTP_EVENT_HEADER_SENT");
    break;
  case HTTP_EVENT_ON_HEADER:
    ESP_LOGI(TAG, "HTTP_EVENT_ON_HEADER, key=%s, value=%s", evt->header_key,
             evt->header_value);
    break;
  case HTTP_EVENT_ON_DATA:
    if (evt->data_len > 0) {
      ESP_LOGI(TAG, "HTTP_EVENT_ON_DATA, len=%d", evt->data_len);
      ESP_LOGD(TAG, "%.*s", evt->data_len,
               (char *)evt->data); // Print received data
      ESP_LOGD(TAG, "Available buffer space: %d",
               response_p->size - buffer_fill);
      if ((buffer_fill + evt->data_len) > response_p->size) {
        memcpy(response_p->buffer, (char *)evt->data,
               response_p->size - buffer_fill);
        response_p->buffer += response_p->size - buffer_fill;
        *response_p->buffer = '\0';
        buffer_fill = response_p->size;
      } else {
        memcpy(response_p->buffer, (char *)evt->data, evt->data_len);
        response_p->buffer += evt->data_len;
        buffer_fill += evt->data_len;
      }

      ESP_LOGD(TAG, "HTTP buffer fill: %d", buffer_fill);
    }
    break;
  case HTTP_EVENT_ON_FINISH:
    ESP_LOGI(TAG, "HTTP_EVENT_ON_FINISH");
    ESP_LOGD(TAG, "HTTP data length: %d", buffer_fill);
    response_p->size = buffer_fill;
    ESP_LOGD(TAG, "HTTP data response_p->size: %d", response_p->size);
    break;
  case HTTP_EVENT_DISCONNECTED:
    ESP_LOGI(TAG, "HTTP_EVENT_DISCONNECTED");
    response_p->size = buffer_fill;
    ESP_LOGD(TAG, "HTTP data response_p->size: %d", response_p->size);
    break;
  default:
    break;
  }
  return err;
}

esp_err_t playlist_fetch(char *url, char *response_buffer,
                         int response_buffer_size) {
  struct response_s {
    char *buffer;
    int size;
  };
  struct response_s response;
  struct response_s *response_p;

  char *buffer_p;
  int cnt = 0;

  esp_err_t err = ESP_OK;

  response_p = &response;
  response.buffer = response_buffer;
  response.size = response_buffer_size;

  esp_http_client_config_t config = {
      .url = url,
      .user_data = (void *)response_p,
      .event_handler = _http_event_handler,
  };

  esp_http_client_handle_t client = esp_http_client_init(&config);

  // Perform the request (this function blocks until the request is completed)
  err = esp_http_client_perform(client);
  cnt = response_p->size;
  ESP_LOGD(TAG, "cnt = response_p->size %d", cnt);
  if (err == ESP_OK) {
    ESP_LOGI(TAG, "HTTP GET Status = %d, content_length = %d",
             esp_http_client_get_status_code(client), response_p->size);
  } else {
    ESP_LOGE(TAG, "HTTP GET request failed: %s", esp_err_to_name(err));
  }
  esp_http_client_cleanup(client);
  ESP_LOGD(TAG, "Response buffer fill size %d", cnt);
  buffer_p = response_buffer + cnt;
  ESP_LOGD(TAG, "response_buffer %p ", buffer_p);
  while (cnt < response_buffer_size) {
    *buffer_p = '\0';
    buffer_p++;
    cnt++;
  }
  ESP_LOGI(TAG, "http client cleaned up");
  return err;
}

/* Many station m3u do not start with the required #EXTM3U
 * so we skip testing for it
 */
esp_err_t m3u_get_uris(char *m3u, stream_t *station) {
  char *m3u_p = NULL;
  char *m3u_p1 = NULL;
  int cnt;

  for (cnt = 0; cnt < MAX_NUM_URIS; cnt++)
    *station->uri[cnt] = '\0';

  cnt = 0;
  m3u_p = m3u;

  while ((cnt < MAX_NUM_URIS) & (*m3u_p != '\0')) {
    m3u_p1 = skip_empty_lines(m3u_p);
    ESP_LOGI(TAG, "line to parse: %.30s...\n", m3u_p1);

    if (*m3u_p1 != '#') {
      line_ncpy(station->uri[cnt], m3u_p1, MAX_URI_LEN);
      ESP_LOGI(TAG, "Found URL: %s", station->uri[cnt]);
      cnt++;
    }
    m3u_p = next_line(m3u_p);
  }
  return ESP_OK;
}

esp_err_t pls_get_uris(char *pls, stream_t *station) {
  char *pls_p = NULL;
  char *pls_p1 = NULL;
  int cnt;

  for (cnt = 0; cnt < MAX_NUM_URIS; cnt++)
    *station->uri[cnt] = '\0';
  cnt = 0;

  pls_p = pls;
  if ((strncmp("[playlist]", pls_p, 10) != 0) &&
      (strncmp("[PLAYLIST]", pls_p, 10) != 0))
    return -1; // not a pls playlist
  pls_p = next_line(pls_p);

  while ((cnt < MAX_NUM_URIS) & (*pls_p != '\0')) {
    pls_p1 = skip_empty_lines(pls_p);
    ESP_LOGI(TAG, "line to parse: %.30s...\n", pls_p1);
    if ((strncmp("File", pls_p1, 4) == 0) ||
        (strncmp("FILE", pls_p1, 4) == 0)) {
      // found a line with stream uri
      pls_p1 = strchr(pls_p1, '=');
      pls_p1++;
      line_ncpy(station->uri[cnt], pls_p1, MAX_URI_LEN);
      ESP_LOGI(TAG, "uri[%d]: %s\n", cnt, station->uri[cnt]);
      cnt++;
    };
    pls_p = next_line(pls_p);
    printf("counts:%d\n", cnt);
  }
  return ESP_OK;
};

bool is_pls(char *buffer) {
  if ((strncmp(buffer, "[playlist]", 10) == 0) ||
      (strncmp(buffer, "[PLAYLIST]", 10) == 0))
    return true;
  else
    return false;
};

esp_err_t auto_get_uris(char *playlist, stream_t *station) {
  ESP_LOGI(TAG, "Fetched %s\n", playlist);

  if (is_pls(playlist)) {
    ESP_LOGI(TAG, "Extract URI from PLS playlist");
    return pls_get_uris(playlist, station);
  } else {
    ESP_LOGI(TAG, "Extract URI from M3U playlist");
    return m3u_get_uris(playlist, station);
  }
}
