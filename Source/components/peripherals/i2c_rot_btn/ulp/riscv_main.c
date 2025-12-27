/**
 * @file riscv_main.c
 * @version 0.9
 * @author  Cbaurtx
 * @date    29.06.2024
 * @copyright MIT License
 * @brief C riscv ULP code of i2c_rot_btn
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
 * ESP32-S3 riscv ULP program to read a rotary encoder and 14 buttons.
 */


#include <stdbool.h>
#include <stdio.h>
#include <stdint.h>
#include "ulp_riscv.h"
#include "ulp_riscv_utils.h"
#include "ulp_riscv_gpio.h"
#include "ulp_riscv_adc_ulp_core.h"

#include "sdkconfig.h"

#define I2C_BTN_STATE_IDLE     0
#define I2C_ROT_STATE_UP       1
#define I2C_ROT_STATE_DOWN     2
#define I2C_BTN_STATE_PRESSED  3
#define I2C_BTN_STATE_RELEASED 4
#ifdef CONFIG_POT0
  #define POT0_VAL_CHANGED       5
#endif
#ifdef CONFIG_POT1
  #define POT1_VAL_CHANGED       6
#endif

#define SDA_HIGH (ulp_riscv_gpio_output_level(CONFIG_I2C_SDA_RTCIO, 1))
#define SDA_LOW (ulp_riscv_gpio_output_level(CONFIG_I2C_SDA_RTCIO, 0))
#define SCL_SDA_HIGH                                                           \
  (REG_SET_FIELD(RTC_GPIO_OUT_W1TS_REG, RTC_GPIO_OUT_DATA_W1TS,                \
                 (1UL << CONFIG_I2C_SDA_RTCIO) |                               \
                     (1UL << CONFIG_I2C_SCL_RTCIO)))
#define SCL_SDA_LOW                                                            \
  (REG_SET_FIELD(RTC_GPIO_OUT_W1TC_REG, RTC_GPIO_OUT_DATA_W1TS,                \
                 (1UL << CONFIG_I2C_SDA_RTCIO) |                               \
                     (1UL << CONFIG_I2C_SCL_RTCIO)))
#define SDA_READ (ulp_riscv_gpio_get_level(CONFIG_I2C_SDA_RTCIO))
#define SCL_HIGH (ulp_riscv_gpio_output_level(CONFIG_I2C_SCL_RTCIO, 1))
#define SCL_LOW (ulp_riscv_gpio_output_level(CONFIG_I2C_SCL_RTCIO, 0))
#define SCL_READ (ulp_riscv_gpio_get_level(CONFIG_I2C_SCL_RTCIO))
#define I2C_NACK    1
#define I2C_ACK     0

/* Refer to NXP I2C user guide UM10204 */
#if CONFIG_I2C_FAST         // I2C runs at 400kUz
const float THD_STA = 0.8;  // START hold time
const float TSU_STA = 0.8;  // (RE)START setup time
const float THD_STO = 0.8;  // STOP hold time
const float THD_DAT = 0.2;  // data hold time
const float TSU_DAT = 0.45; // data setup time
const float TVD_ACK = 1.1;  // acknowledge  valid acknowledge time
const float TVD_DAT = 1.1;  // data valid acknowledge time
const float T_HIGH  = 0.8;  // clk high time
const float T_LOW   = 1.5;  // clk low time
const float T_BUF   = 1.5;  // bus free time
#endif

#if CONFIG_I2C_STANDARD      // I2C runs at 100kUz
const float THD_STA = 4.0;   // START hold time
const float TSU_STA = 4.7;   // (RE)START setup time
const float THD_STO = 4.0;   // STOP hold time
const float THD_DAT = 5.0;   // data hold time
const float TSU_DAT = 0.25;  // data setup time
const float TVD_ACK = 3.45;  // acknowledge valid acknowledge time
const float TVD_DAT = 3.45;  // data valid acknowledge time
const float T_HIGH  = 4.0;   // clk high time
const float T_LOW   = 4.7;   // clk low time
const float T_BUF   = 4.7;   // bus free time
#endif

#define I2C_OK 0
#define I2C_ERR_ACK 1        // I2C slave acknowledge error
#define I2C_ERR_ARB_CLAIM 2  // Unable to claim the I2C bus (SDA or SCL high)
#define I2C_ERR_ARB_TX 4     // Unable to send as SDA is already low

/* TCA9555 registers */
#define INPUT_PORT0 0x00    // send to this register to read from port 0
#define INPUT_PORT1 0x01    // send to this register to read from port 1
#define OUTPUT_PORT0 0x02   // send to this register to write to port 0
#define OUTPUT_PORT1 0x03   // send to this register to write to port 1
#define INV_PORT0 0x04      // invert outputs mask port 0
#define INV_PORT1 0x05      // invert outputs mask port 1
#define CONF_PORT0 0x06     // configure port 0 IOs as input or output
#define CONF_PORT1 0x07     // configure port 1 IOs as input or output

#define DELAY(wait_us) ulp_riscv_delay_cycles((wait_us)*ULP_RISCV_CYCLES_PER_US)

/* shared variables (with main processors) */
volatile uint32_t i2c_err = I2C_OK;      // no I2C error
volatile uint32_t count_m = 0x00800000;  // count is unsigned and 28 bit. Set to middle
volatile uint32_t btn_data = 0;    // buttons pressed. Each bit correxponds to a button
volatile uint32_t evt = 0;         // event code indicating button pressed / released
                                   // Encoder rotated clockwise or counterclockwise

volatile uint32_t seq = 0;

#ifdef CONFIG_POT0
  volatile uint32_t pot0_val;
#endif

#ifdef CONFIG_POT1
  volatile uint32_t pot1_val;
#endif



/** Claim I2C bus, set error if bus cannot be claimed within timeout
 * SDA and SCL are both high on return
 */
void i2c_claim(void) {
  uint16_t i2c_arb_timeout;

  SCL_SDA_HIGH;        // esp32 itself must not block the I2C bus
  DELAY(T_BUF);
  for (i2c_arb_timeout = CONFIG_I2C_ARB_TIMEOUT; i2c_arb_timeout > 0;
       i2c_arb_timeout--) {
    if ((SDA_READ == 1) && (SCL_READ == 1)) // SDA and SCL high, I2C bus is free
       break;
    DELAY(1.0);
    }
    if ((SDA_READ != 1) || (SCL_READ != 1))  // I2C bus in not free
      i2c_err |= I2C_ERR_ARB_CLAIM;

  seq = 0x01;
  }


/** I2C START condition, SCL and SDA must be already high when calling this
 * SDA and SCL low on return
 */
void i2c_start(void) {
  DELAY(TSU_STA);
  SDA_LOW;
  DELAY(THD_STA);
  SCL_LOW;
  seq = 0x02;
  }


/** I2C RESTART condition
 * SDA and SCL low on return
 */
void i2c_restart(void) {
  SCL_SDA_HIGH;
#ifdef CONFIG_I2C_CLOCK_STRETCHING
  while (SCL_READ == 0);  // allow for clock stretching
#endif
  DELAY(TSU_STA);
  SDA_LOW;
  DELAY(THD_STA);
  SCL_LOW;
  seq = 0x03;
  }


/** I2C STOP condition, SDA and SCL must be low already
 * SDA and SCL high on return
 */
void i2c_stop(void) {
  SCL_HIGH;
#ifdef CONFIG_I2C_CLOCK_STRETCHING
  while (SCL_READ == 0);  // Clock stretching
#endif
  DELAY(THD_STO);
  SDA_HIGH;
  DELAY(T_BUF);
  seq = 0xff;
  }


/** Transmit 8 bit data to slave and read ack/nack; SCL must be already low
 * SDA and SCL low on return
 */
int i2c_tx_8(uint8_t dat) {
  uint8_t count;
  uint8_t nack;

  SCL_LOW;
  DELAY(T_LOW);
  SDA_LOW;
  seq = 0x10;

  for (count = 8; count > 0; count--) {
    (dat & 0x80) ? SDA_HIGH : SDA_LOW;
    DELAY(TSU_DAT);
    SCL_HIGH;
#ifdef CONFIG_I2C_CLOCK_STRETCHING
    while (SCL_READ == 0);  // allow for clock stretching
#endif
    if ((dat & 0x80) && (!SDA_READ)) // arbitration error
       i2c_err |= I2C_ERR_ARB_TX;
    DELAY(T_HIGH);
    SCL_LOW;
    dat <<= 1;
    DELAY(THD_DAT);
    seq = 0x10 + count;
    // SDA low or high; SCL low at end of loop
    }
  seq = 0x1a;
  SCL_SDA_HIGH;             // so slave can change SDA
#ifdef CONFIG_I2C_CLOCK_STRETCHING
  while (SCL_READ == 0);    // allow for clock stretching
#endif
  DELAY(TVD_ACK);
  seq = 0x1b;
  nack = SDA_READ;          // read acknowledge bit
  if (nack)
    i2c_err |= I2C_ERR_ACK;
  DELAY(T_HIGH);
  SCL_SDA_LOW;
  seq = 0x1f;
  return nack;
  }


/** Read 8 bits from slave and transmit ack / nack, SDA and SCL low on return
 * @param[in] ack / nack
 * @return 8 bit of data read from I2C bus
 */
int i2c_rx_8(uint8_t nack) {
  uint8_t count;
  uint8_t rx_data;

  SCL_LOW;
  DELAY(T_LOW);
  rx_data = 0x00;
  SDA_HIGH;                 // so slave can change SDA
  seq = 0x20;

  for (count = 8; count > 0; count--) {
    rx_data <<= 1;
    SCL_HIGH;
#ifdef CONFIG_I2C_CLOCK_STRETCHING
    while (SCL_READ == 0);  // allow for clock stretching
#endif
    DELAY(TVD_DAT);
    rx_data |= SDA_READ;
    SCL_LOW;
    DELAY(T_LOW);
    /* SDA low or high; SCL low at end of loop */
    seq = 0x20 + count;
    }
  seq = 0x2a;

  /* send ACK / NACK */
  nack? SDA_HIGH : SDA_LOW;
  DELAY(TSU_DAT);
  SCL_HIGH;
#ifdef CONFIG_I2C_CLOCK_STRETCHING
  while (SCL_READ == 0);  // allow for clock stretching
#endif
  DELAY(T_HIGH);
  seq = 0x2b;
  SCL_LOW;
  DELAY(T_LOW);
  SDA_LOW;
  seq = 0x2f;
  return(rx_data);
  }


/** Write to a register of the I2C slave
 * @param[in] slave_address: slave address of I2C slave
 * @param[in] reg_address: slave device register to wirte to
 * @param[in] data: data to be written to the register with address reg_address
 */
void i2c_write_slave_register(uint8_t slave_address, uint8_t reg_address,
                             uint8_t data) {
  i2c_claim();
  i2c_start();
  i2c_tx_8(slave_address << 1);
  i2c_tx_8(reg_address);
  i2c_tx_8(data);
  i2c_stop();
  }


/** Read from a register of the I2C slave
 * @param[in] slave_address: slave address of I2C slave
 * @param[in] reg_address: slave device register to wirte to
 * @return: data read from the register with address reg_address
 */
int i2c_read_slave_register(uint8_t slave_address, uint8_t reg_address) {
  uint8_t data;

  i2c_claim();
  i2c_start();
  i2c_tx_8(slave_address << 1);
  i2c_tx_8(reg_address);
  i2c_restart();
  i2c_tx_8((slave_address << 1) | 0x01);
  data = i2c_rx_8(I2C_NACK);
  i2c_stop();
  return(data);
  }


/** Read from two registers with sequentail register address of the I2C slave
 * @param[in] slave_address: slave address of I2C slave
 * @param[in] reg_address: slave device first register to wirte to
 * @return: data read from the registers with addresses reg_address and
 *          reg_address + 1
 */
int i2c_read_2_slave_registers(uint8_t slave_address, uint8_t reg_address) {
  uint16_t data;
  i2c_claim();
  i2c_start();
  i2c_tx_8(slave_address << 1);
  i2c_tx_8(reg_address);
  i2c_restart();
  i2c_tx_8((slave_address << 1) | 0x01);
  data = i2c_rx_8(I2C_ACK);
  data |= i2c_rx_8(I2C_NACK) << 8;
  i2c_stop();
  return(data);
  }


int main(void) {
  uint32_t data = 0;       // data read from I2C expander ports 0 and 1
  uint32_t prev_data = 0;
  uint32_t rot_data = 0;   // data masked for rotary encoder (port 0.0 and 0,1)
  uint32_t prev_rot_data = 0;
  uint32_t btn_prev_data = 0;
  bool was_pushed = false;

#ifdef CONFIG_POT0
  uint32_t pot0_curr_sh = 0;
  uint32_t pot0_prev_val = 0;
  uint32_t pot0_curr = 0;
  uint32_t pot0_avg = 0;
  uint32_t pot0_curr_masked = 0;
#endif

#ifdef CONFIG_POT1
  uint32_t pot1_curr_sh = 0;
  uint32_t pot1_prev_val = 0;
  uint32_t pot1_curr = 0;
  uint32_t pot1_avg = 0;
  uint32_t pot1_curr_masked = 0;
#endif

  uint32_t count;

  // invert all inputs as button and encoder contacts connect to ground
  i2c_write_slave_register(CONFIG_I2C_SLAVE_ADR, INV_PORT0, 0xff);
  i2c_write_slave_register(CONFIG_I2C_SLAVE_ADR, INV_PORT1, 0xff);

#ifdef CONFIG_POT0
  // initial pot0 read so we start looping with the correct value of pot0_val
  pot0_avg = ulp_riscv_adc_read_channel(ADC_UNIT_1, CONFIG_POT0_ADC_CHANNEL);
  for (count = 0; count < 65525; count ++) {
    pot0_curr = ulp_riscv_adc_read_channel(ADC_UNIT_1, CONFIG_POT0_ADC_CHANNEL);
    pot0_avg = ((pot0_avg << 7) - ((pot0_avg - pot0_curr) << 2)) >> 7;  // fading memory average
    }
  pot0_curr_sh = (pot0_avg + CONFIG_POT0_OFFSET) >> 8;
  pot0_val = pot0_curr_sh;
  pot0_prev_val = pot0_val;
#endif

#ifdef CONFIG_POT1
  // initial pot0 read so we start looping with the correct value of pot0_val
  pot1_avg = ulp_riscv_adc_read_channel(ADC_UNIT_1, CONFIG_POT1_ADC_CHANNEL);
  for (count = 0; count < 65525; count ++) {
    pot1_curr = ulp_riscv_adc_read_channel(ADC_UNIT_1, CONFIG_POT1_ADC_CHANNEL);
    pot1_avg = ((pot1_avg << 7) - ((pot1_avg - pot1_curr) << 2)) >> 7;  // fading memory average
    }
  pot1_curr_sh = (pot1_avg + CONFIG_POT1_OFFSET) >> 8;
  pot1_val = pot1_curr_sh;
  pot1_prev_val = pot1_val;
#endif

  for(;;) {
#ifdef CONFIG_POT0
    pot0_curr = ulp_riscv_adc_read_channel(ADC_UNIT_1, CONFIG_POT0_ADC_CHANNEL);
    pot0_avg = ((pot0_avg << 7) - ((pot0_avg - pot0_curr) << 2)) >> 7;  // fading memory average
    pot0_curr_masked = (pot0_avg + CONFIG_POT0_OFFSET) & 0xff;
    if ((pot0_curr_masked > 120) && (pot0_curr_masked < 136)) { // outside deadband
        pot0_curr_sh = (pot0_avg + CONFIG_POT0_OFFSET) >> 8;  // reduce to 16 values
        if (pot0_prev_val != pot0_curr_sh) {    // if value changed => evt to main processor
            pot0_prev_val = pot0_curr_sh;
            pot0_val = pot0_curr_sh;
            evt = POT0_VAL_CHANGED;
            ulp_riscv_wakeup_main_processor(); // triggers main processor interrupt
        }
    }
#endif

#ifdef CONFIG_POT1
    pot1_curr = ulp_riscv_adc_read_channel(ADC_UNIT_1, CONFIG_POT1_ADC_CHANNEL);
    pot1_avg = ((pot1_avg << 7) - ((pot1_avg - pot1_curr) << 2)) >> 7;  // fading memory average
    pot1_curr_masked = (pot1_avg + CONFIG_POT1_OFFSET) & 0xff;
    if ((pot1_curr_masked > 120) && (pot1_curr_masked < 136)) { // outside deadband
        pot1_curr_sh = (pot1_avg + CONFIG_POT1_OFFSET) >> 8;  // reduce to 16 values
        if (pot1_prev_val != pot1_curr_sh) {    // if value changed => evt to main processor
            pot1_prev_val = pot1_curr_sh;
            pot1_val = pot1_curr_sh;
            evt = POT1_VAL_CHANGED;
            ulp_riscv_wakeup_main_processor(); // triggers main processor interrupt
        }
    }
#endif

    data = i2c_read_2_slave_registers(CONFIG_I2C_SLAVE_ADR, INPUT_PORT0);
    if (data != prev_data) {                        // did any input change?

#ifdef CONFIG_ENABLE_TEST_POINT_OUT           // toggle test point
       ulp_riscv_gpio_output_level(CONFIG_TEST_POINT_RTCIO,
              !ulp_riscv_gpio_get_level(CONFIG_TEST_POINT_RTCIO));
#endif
      rot_data = data & 0x0003;
      btn_data = (data >> 2) & 0x7fff;

      if (rot_data != prev_rot_data) {   // may include invalid transitions
#if CONFIG_AB_ENCODER
          if (rot_data == 0x03) {        // AB encoder transitioned to detend
            if (prev_rot_data == 0x01) { // rotated clockwise
              count_m++;
              evt = I2C_ROT_STATE_UP;
              ulp_riscv_wakeup_main_processor(); // triggers main processor interrupt
              }
            if (prev_rot_data == 0x02) { // rotated counterclockwise
              count_m--;
              evt = I2C_ROT_STATE_DOWN;
              ulp_riscv_wakeup_main_processor(); // triggers main processor interrupt
              }
            }
#else
          // two buttons connected to port 0.0 and 0.1 emulate a rotary encoder
          if (prev_rot_data == 0) {         // btn 1 and 2 were released
            DELAY(CONFIG_WAIT_DEBOUNCE_SET);
            if (rot_data == (i2c_read_2_slave_registers(CONFIG_I2C_SLAVE_ADR,
              INPUT_PORT0) & 0x0003)) {  // data did not change, no bounce
              if (rot_data == 0x01) {
                count_m--;
                evt = I2C_ROT_STATE_DOWN;
                ulp_riscv_wakeup_main_processor(); // triggers main processor interrupt
                }
              if (rot_data == 0x02) {
                count_m++;
                evt = I2C_ROT_STATE_UP;
                ulp_riscv_wakeup_main_processor(); // triggers main processor interrupt
                }
              }

#endif
        prev_rot_data = rot_data;
        } else {

        // a button changed, wait for debounce and check if still changed
        DELAY(CONFIG_WAIT_DEBOUNCE_SET);
        if (was_pushed) {            // button now needs to be released
          if (0 == (i2c_read_2_slave_registers(CONFIG_I2C_SLAVE_ADR,
              INPUT_PORT0) & 0xfffc)) {
            evt = I2C_BTN_STATE_RELEASED;
            was_pushed = false;
            ulp_riscv_wakeup_main_processor(); // triggers main processor interrupt
            };
          } else {
            if ((btn_data << 2) == (i2c_read_2_slave_registers(CONFIG_I2C_SLAVE_ADR,
                                  INPUT_PORT0) & 0xfffc)) {
              evt = I2C_BTN_STATE_PRESSED;
              was_pushed = true;
              ulp_riscv_wakeup_main_processor(); // triggers main processor interrupt
              };
            }
        }
      prev_data = data;
      }
    }
  }
