/**
 * @file i2c_rot_btn.c
 * @version 0.9
 * @author  Cbaurtx
 * @date    29.06.2024
 * @copyright MIT License
 * @brief ESP32-S3 adf component of i2c_rot_btn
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
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <stdbool.h>

#include "driver/adc.h"
#include "driver/rtc_io.h"
#include "esp_adc/adc_oneshot.h"
#include "ulp_adc.h"

#include "esp_task.h"
#include "esp_err.h"
#include "esp_log.h"
#include "ulp_main.h"
#include "ulp_riscv.h"

#include "audio_element.h"
#include "audio_event_iface.h"
#include "audio_pipeline.h"
#include "esp_event.h"

#include "i2c_rot_btn.h"
#include "sdkconfig.h"

static const char *TAG = "i2c_rot_btn.c";

extern const uint8_t ulp_main_bin_start[] asm("_binary_ulp_main_bin_start");
extern const uint8_t ulp_main_bin_end[] asm("_binary_ulp_main_bin_end");

/* for watch dog */
int old_seq = 0;
int cnt_seq = 0;
int max_cnt = 0;
int err_seq = -1;

#define MAX_CNT_SEQ 5

/* shared with ISR */
static TaskHandle_t volatile recv_task;
static uint32_t volatile rot_btn_code;
static audio_event_iface_msg_t msg;

static audio_event_iface_handle_t evt_iface;

static void init_ulp_program(void);
static void rot_btn_isr(void *);

int clamp_int(int value, int min_num, int max_num) {
  if (value < min_num)
    return min_num;
  if (value > max_num)
    return max_num;
  return value;
}

/* watch dog which is resetting the riscv ulp if it hangs */
void watch_ulp(void *pvParameter) {
  for (;;) {
    if (ulp_seq == old_seq) {
      cnt_seq++;
      if (cnt_seq > max_cnt)
        max_cnt = cnt_seq;
    } else
      cnt_seq = 0;
    old_seq = ulp_seq;

    if (cnt_seq >= MAX_CNT_SEQ) { // watch dog counter expired
      ESP_LOGI(TAG, "RiscV seq = 0x%02lx, err = 0x%02lx ", ulp_seq,
               ulp_i2c_err);
      ESP_LOGI(TAG, "RiscV err_cnt = 0x%02x, max_cnt = 0x%02x ", cnt_seq,
               max_cnt);
      if (err_seq > -1)
        ESP_LOGI(TAG, "RiscV err_seq = 0x%02x", err_seq);

      cnt_seq = 0;
      err_seq = ulp_seq;
      ulp_i2c_err = 0;
      ESP_LOGI(TAG, "Reset RiscV ULP");
      ulp_riscv_reset();
    }
    vTaskDelay(333 / portTICK_PERIOD_MS);
  }
}

/**
 * Read POT0 at start-up
 * Must not be called once UlP programm was started
 */
int read_pot0(void) {
  int pot0_avg;
  int pot0_curr;
  int pot0_curr_sh;
  int count;
  adc_oneshot_unit_handle_t adc1_handle;

  adc_oneshot_unit_init_cfg_t init_config = {
      .unit_id = ADC_UNIT_1 // Specify ADC unit
  };
#ifdef CONFIG_POT0
  // Initialize ADC1 channel CONFIG_POT0_ADC_CHANNEL
  ESP_ERROR_CHECK(adc_oneshot_new_unit(&init_config, &adc1_handle));
  adc_oneshot_chan_cfg_t config = {.bitwidth = ADC_BITWIDTH_12,
                                   .atten = ADC_ATTEN_DB_6};
  ESP_ERROR_CHECK(adc_oneshot_config_channel(adc1_handle,
                                             CONFIG_POT0_ADC_CHANNEL, &config));

  /* Read samples */
  ESP_ERROR_CHECK( // set average to 1st sample
      adc_oneshot_read(adc1_handle, CONFIG_POT0_ADC_CHANNEL, &pot0_avg));
  for (count = 0; count < 1024; count++) {
    ESP_ERROR_CHECK(
        adc_oneshot_read(adc1_handle, CONFIG_POT0_ADC_CHANNEL, &pot0_curr));
    pot0_avg = ((pot0_avg << 7) - ((pot0_avg - pot0_curr) << 2)) >>
               7; // fading memory average
  }

  /* Tear down ADC1 so it can be claimed by ULP */
  ESP_ERROR_CHECK(adc_oneshot_del_unit(adc1_handle));

  pot0_curr_sh = (pot0_avg + CONFIG_POT0_OFFSET) >> 8;
  ESP_LOGI(TAG, "Read POT0 value: %d", pot0_curr_sh);
#else
  pot0_curr_sh = 0;
#endif
  return (pot0_curr_sh);
}


/**
 * Read POT1 at start-up
 * Must not be called once UlP programm was started
 */
int read_pot1(void) {
  int pot1_avg;
  int pot1_curr;
  int pot1_curr_sh;
  int count;
  adc_oneshot_unit_handle_t adc1_handle;

  adc_oneshot_unit_init_cfg_t init_config = {
      .unit_id = ADC_UNIT_1 // Specify ADC unit
  };
#ifdef CONFIG_POT1
  // Initialize ADC1 channel CONFIG_POT1_ADC_CHANNEL
  ESP_ERROR_CHECK(adc_oneshot_new_unit(&init_config, &adc1_handle));
  adc_oneshot_chan_cfg_t config = {.bitwidth = ADC_BITWIDTH_12,
                                   .atten = ADC_ATTEN_DB_6};
  ESP_ERROR_CHECK(adc_oneshot_config_channel(adc1_handle,
                                             CONFIG_POT1_ADC_CHANNEL, &config));

  /* Read samples */
  ESP_ERROR_CHECK( // set average to 1st sample
      adc_oneshot_read(adc1_handle, CONFIG_POT1_ADC_CHANNEL, &pot1_avg));
  for (count = 0; count < 1024; count++) {
    ESP_ERROR_CHECK(
        adc_oneshot_read(adc1_handle, CONFIG_POT1_ADC_CHANNEL, &pot1_curr));
    pot1_avg = ((pot1_avg << 7) - ((pot1_avg - pot1_curr) << 2)) >>
               7; // fading memory average
  }

  /* Tear down ADC1 so it can be claimed by ULP */
  ESP_ERROR_CHECK(adc_oneshot_del_unit(adc1_handle));

  pot1_curr_sh = (pot1_avg + CONFIG_POT0_OFFSET) >> 8;
  ESP_LOGI(TAG, "Read POT1 value: %d", pot1_curr_sh);
#else
  pot1_curr_sh = 0;
#endif
  return (pot1_curr_sh);
}


static esp_err_t event_on_cmd(audio_event_iface_msg_t *msg, void *context) {
  ESP_LOGI(TAG, "receive evt msg cmd = %d, source addr = %x, type = %d",
           msg->cmd, (int)msg->source, msg->source_type);
  if (msg->cmd == 9) {
    return ESP_FAIL;
  }
  return ESP_OK;
}

void rot_btn_i2c_init(audio_event_iface_handle_t rot_btn_evt) {

  ESP_LOGI(TAG, "inside rot_btn_i2c_init");
#ifdef CONFIG_POT0
  ulp_adc_cfg_t cfg = {
      .adc_n = ADC_UNIT_1,
      .channel = CONFIG_POT0_ADC_CHANNEL,
      .width = ADC_WIDTH_BIT_12,
      .atten = ADC_ATTEN_DB_6,
      .ulp_mode = ADC_ULP_MODE_RISCV,
  };
  ESP_ERROR_CHECK(ulp_adc_init(&cfg));
#endif
  /* define adf events (internal queue) for rot_btn_i2c */
  audio_event_iface_cfg_t evt_cfg = AUDIO_EVENT_IFACE_DEFAULT_CFG();
  evt_cfg.context = &evt_iface;
  evt_cfg.on_cmd = event_on_cmd;
  evt_cfg.internal_queue_size = 10;
  evt_cfg.external_queue_size = 10;
  evt_cfg.queue_set_size = 10;
  evt_iface = audio_event_iface_init(&evt_cfg);
  audio_event_iface_set_msg_listener(evt_iface, rot_btn_evt);

  msg.source_type = (0x01 << 20) + 18; // Source type
  msg.source = NULL; // Handle or pointer to source
  msg.cmd = AUDIO_EVENT_ROT_BTN;
  msg.data_len = 0;
  ESP_LOGI(TAG, "Custom audio event initialized");

  /* Configure SCL as open drain ourput with RTCIO read */
  ESP_ERROR_CHECK(rtc_gpio_init(CONFIG_I2C_SCL_RTCIO));
  ESP_ERROR_CHECK(rtc_gpio_set_direction(CONFIG_I2C_SCL_RTCIO,
                                         RTC_GPIO_MODE_INPUT_OUTPUT_OD));
  ESP_ERROR_CHECK(rtc_gpio_pullup_dis(CONFIG_I2C_SCL_RTCIO));
  ESP_ERROR_CHECK(rtc_gpio_hold_dis(CONFIG_I2C_SCL_RTCIO));

  /* Configure SDA as open drain ourput with RTCIO read */
  ESP_ERROR_CHECK(rtc_gpio_init(CONFIG_I2C_SDA_RTCIO));
  ESP_ERROR_CHECK(rtc_gpio_set_direction(CONFIG_I2C_SDA_RTCIO,
                                         RTC_GPIO_MODE_INPUT_OUTPUT_OD));
  ESP_ERROR_CHECK(rtc_gpio_pullup_dis(CONFIG_I2C_SDA_RTCIO));
  ESP_ERROR_CHECK(rtc_gpio_hold_dis(CONFIG_I2C_SDA_RTCIO));

#ifdef CONFIG_ENABLE_CHG_EXP_IO
  // Configure expander INT signal as input */
  ESP_ERROR_CHECK(rtc_gpio_init(CONFIG_CHG_EXP_IO));
  ESP_ERROR_CHECK(
      rtc_gpio_set_direction(CONFIG_CHG_EXP_IO, RTC_GPIO_MODE_INPUT_ONLY));
  ESP_ERROR_CHECK(rtc_gpio_pullup_dis(CONFIG_CHG_EXP_IO));
  ESP_ERROR_CHECK(rtc_gpio_hold_dis(CONFIG_CHG_EXP_IO));
#endif

#ifdef CONFIG_ENABLE_TEST_POINT_OUT
  ESP_ERROR_CHECK(rtc_gpio_init(CONFIG_TEST_POINT_RTCIO));
  ESP_ERROR_CHECK(rtc_gpio_set_direction(CONFIG_TEST_POINT_RTCIO,
                                         RTC_GPIO_MODE_INPUT_OUTPUT));
  ESP_ERROR_CHECK(rtc_gpio_pulldown_dis(CONFIG_TEST_POINT_RTCIO));
  ESP_ERROR_CHECK(rtc_gpio_pullup_dis(CONFIG_TEST_POINT_RTCIO));
  ESP_ERROR_CHECK(rtc_gpio_hold_dis(CONFIG_TEST_POINT_RTCIO));
#endif

  ulp_riscv_isr_register(rot_btn_isr, NULL, ULP_RISCV_SW_INT);

  /* init riscv ULP */
  init_ulp_program();

  /* start new task to whatch ulp */
  TaskHandle_t xHandle_i2c_rot_btn;
  xTaskCreate(watch_ulp, "watch_ulp",
              // configMINIMAL_STACK_SIZE,
              8192, NULL, ESP_TASK_PRIO_MIN + 1, &xHandle_i2c_rot_btn);
  ESP_LOGI(TAG, "Created i2c_rot_btn task with priority %d",
           uxTaskPriorityGet(xHandle_i2c_rot_btn));
};

void rot_btn_i2c_destroy(void) {
  // audio_event_iface_destroy(evt);
  ulp_riscv_isr_deregister(rot_btn_isr, NULL, ULP_RISCV_SW_INT);
}

/* Init and run riscv ulp program*/
static void init_ulp_program(void) {
  ESP_ERROR_CHECK(ulp_riscv_load_binary(
      ulp_main_bin_start, (ulp_main_bin_end - ulp_main_bin_start)));
  ESP_LOGI(TAG, "Loaded riscv ULP");

  ESP_ERROR_CHECK(ulp_riscv_run());
  ESP_LOGI(TAG, "Started riscv ULP");
}

/**
 * ULP interrupt service routine. ULP interrupt triggered when ULP executes
 * 'wake' instruction and the Xtensa is not sleeping.
 */
static void IRAM_ATTR rot_btn_isr(void *arg) {

  if ((ulp_evt == 0x03) || (ulp_evt == 0x04)) {
    msg.data = (void *)((ulp_i2c_err << 27) | (ulp_btn_data << 3) | ulp_evt);
  } else if ((ulp_evt == 0x01) || (ulp_evt == 0x02)) {
    msg.data = (void *)((ulp_i2c_err << 27) | (ulp_count_m << 3) | ulp_evt);
  } else if (ulp_evt == 0x05) {
#ifdef CONFIG_POT0
    msg.data = ulp_pot0_val << 3 | ulp_evt;
#endif
  } else if (ulp_evt == 0x06) {
#ifdef CONFIG_POT1
    msg.data = ulp_pot1_val << 3 | ulp_evt;
#endif
  }
  ulp_evt = 0;

  audio_event_iface_cmd_from_isr(evt_iface, &msg);
  portYIELD_FROM_ISR();
}
