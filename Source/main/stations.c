#include "stations.h"
#include "audio.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_peripherals.h"
#include "periph_spiffs.h"
#include "sys/stat.h"

static const char *TAG = "stations.c";

FILE *file;

int clamp(int value, int min_num, int max_num) {
  if (value < min_num)
    return min_num;
  if (value > max_num)
    return max_num;
  return value;
};


esp_err_t get_default_channel(uint8_t *default_channel) {
  file = fopen(STATION_FILE_NAME, "rb");
  if (file == NULL) {
    ESP_LOGE(TAG, "Could not open %s", STATION_FILE_NAME);
    return ESP_FAIL;
  };
  if (fread(default_channel, sizeof(uint8_t), 1, file) != 1) {
    ESP_LOGE(TAG, "Station file read error");
    fclose(file);
    return ESP_FAIL;
  };
  ESP_LOGI(TAG, "Read default station %d", (int)*default_channel);
  fclose(file);
  return ESP_OK;
}


esp_err_t get_default_volume(uint8_t *default_volume) {
  file = fopen(STATION_FILE_NAME, "rb");
  if (file == NULL) {
    ESP_LOGE(TAG, "Could not open %s", STATION_FILE_NAME);
    return ESP_FAIL;
  };

  fseek(file, sizeof(uint8_t), SEEK_SET);

  if (fread(default_volume, sizeof(uint8_t), 1, file) != 1) {
    ESP_LOGE(TAG, "Station file read error");
    fclose(file);
    return ESP_FAIL;
  };
  ESP_LOGI(TAG, "Read default volume %d", (int)*default_volume);
  fclose(file);
  return ESP_OK;
}


esp_err_t get_station(stream_t *station, unsigned int num) {
  unsigned int max_station;

  if (num > CONFIG_NUM_STATIONS) {
    ESP_LOGE(TAG, "Station number larger than CONFIG_NUM_STATIONS");
    return ESP_FAIL;
  };
  file = fopen(STATION_FILE_NAME, "rb");
  if (file == NULL) {
    ESP_LOGE(TAG, "Could not open %s", STATION_FILE_NAME);
    return ESP_FAIL;
  };
  fseek(file, 0, SEEK_END);
  max_station = (ftell(file) - 1) / sizeof(stream_t) - 2;

  if (fseek(file,
            clamp(num, 0, max_station) * sizeof(stream_t) + 2 * sizeof(uint8_t),
            SEEK_SET) != 0) {
    ESP_LOGE(TAG, "Station file seek error");
    fclose(file);
    return ESP_FAIL;
  };
  if (fread(station, sizeof(stream_t), 1, file) != 1) {
    ESP_LOGE(TAG, "Station file read error");
    fclose(file);
    return ESP_FAIL;
  };
  fclose(file);

  return ESP_OK;
};

esp_err_t scan_get_start(void) {
  file = fopen(STATION_FILE_NAME, "rb");
  if (file == NULL) {
    ESP_LOGE(TAG, "Could not open %s for reading", STATION_FILE_NAME);
    return ESP_FAIL;
  };
  fseek(file, 2 * sizeof(uint8_t), SEEK_SET); // skip default channel setting
  return ESP_OK;
};

esp_err_t scan_get_finish(void) {
  fclose(file);
  return ESP_OK;
};

esp_err_t get_next_station(stream_t *station) {
  if (fread(station, sizeof(stream_t), 1, file) != 1) {
    ESP_LOGE(TAG, "Station file read error");
    return ESP_FAIL;
  };
  ESP_LOGI(TAG, "Next station: %s",station->name);
  return ESP_OK;
};

esp_err_t scan_set_start(void) {
  file = fopen(STATION_FILE_NAME, "wb");
  if (file == NULL) {
    ESP_LOGE(TAG, "Could not open %s for writing", STATION_FILE_NAME);
    return ESP_FAIL;
  };
  ESP_LOGD(TAG, "Opened %s for writing", STATION_FILE_NAME);
  // fseek(file, sizeof(uint8_t), SEEK_SET); // skip default channel setting
  return ESP_OK;
};

esp_err_t scan_set_finish(void) {
  fclose(file);
  ESP_LOGD(TAG, "Closed %s for writing", STATION_FILE_NAME);
  return ESP_OK;
};

esp_err_t set_next_station(stream_t *station) {
  if (fwrite(station, sizeof(stream_t), 1, file) != 1) {
    ESP_LOGE(TAG, "Station file write error");
    return ESP_FAIL;
  };
  ESP_LOGD(TAG, "Writing to %s OK", STATION_FILE_NAME);
  return ESP_OK;
};

esp_err_t set_default_channel(uint8_t channel) {
  if (fwrite(&channel, sizeof(uint8_t), 1, file) != 1) {
    ESP_LOGE(TAG, "Station file write error");
    return ESP_FAIL;
  };
  ESP_LOGI(TAG, "Writing default channel to %s OK", STATION_FILE_NAME);
  return ESP_OK;
};


esp_err_t set_default_volume(uint8_t volume) {
  if (fwrite(&volume, sizeof(uint8_t), 1, file) != 1) {
    ESP_LOGE(TAG, "Station file write error");
    return ESP_FAIL;
  };
  ESP_LOGI(TAG, "Writing default volume to %s OK", STATION_FILE_NAME);
  return ESP_OK;
};
