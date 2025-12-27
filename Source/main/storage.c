/**
 * @file storage.c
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

#include "storage.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_peripherals.h"
#include "esp_spiffs.h"
#include "periph_spiffs.h"
#include "nvs_flash.h"
#include "sys/stat.h"
#include <dirent.h>
#include <string.h>

static const char *TAG = "storage.c";


/**
 * @brief function to initialize NVS. Separate from other net-connect functions
 * as NVS might be used by non WiFi modules as well.
 * @return ESP_OK (success) of ESP_FAIL (no success)
 */
esp_err_t nvs_init(void) {
  esp_err_t ret = nvs_flash_init();
  if (ret == ESP_ERR_NVS_NO_FREE_PAGES ||
      ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
    ESP_ERROR_CHECK(nvs_flash_erase());
    ret = nvs_flash_init();
  }
  return ret;
}


void storage_init(esp_periph_handle_t set) {
  // esp_periph_config_t periph_cfg = DEFAULT_ESP_PERIPH_SET_CONFIG();
  // esp_periph_set_handle_t set = esp_periph_set_init(&periph_cfg);

  ESP_LOGI(TAG, "Mount spiffs");
  // Initialize Spiffs peripheral
  periph_spiffs_cfg_t spiffs_cfg = {.root = "/spiffs",
                                    .partition_label = NULL,
                                    .max_files = 5,
                                    .format_if_mount_failed = true};
  esp_periph_handle_t spiffs_handle = periph_spiffs_init(&spiffs_cfg);

  // Start spiffs
  esp_periph_start(set, spiffs_handle);

  // Wait until spiffs is mounted
  while (!periph_spiffs_is_mounted(spiffs_handle)) {
    vTaskDelay(500 / portTICK_PERIOD_MS);
  }
}

int file_exists(char *path) {
  struct stat file_stat;

  if (stat(path, &file_stat) == 0)
    return ESP_OK;
  else
    return ESP_FAIL;
};


int storage_list(void) {
  DIR *dir = opendir("/spiffs");
  if (!dir) {
    ESP_LOGE(TAG, "Failed to open SPIFFS directory");
    return ESP_FAIL;
  }

  ESP_LOGI(TAG, "List SPIFFS");
  struct dirent *entry;
  while ((entry = readdir(dir)) != NULL) {
    ESP_LOGI(TAG, "%s", entry->d_name);
  }
  closedir(dir);
  ESP_LOGI(TAG, "____________________________________\n");
  return ESP_OK;
}
