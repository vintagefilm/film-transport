#include "lamp_hw.h"

#include "console.h"
#include "lamp_test.h"
#include "main.h"

#include <stdio.h>

extern TIM_HandleTypeDef htim1;

static lamp_test_t lamp;
static uint8_t (*busy_fn)(void);
static uint8_t (*alarm_fn)(void);
static uint8_t tim_ready;

static const uint16_t lamp_pins[4] = {
    LAMP1_Pin, LAMP2_Pin, LAMP3_Pin, LAMP4_Pin};
static const uint32_t lamp_channels[4] = {
    TIM_CHANNEL_1, TIM_CHANNEL_2, TIM_CHANNEL_3, TIM_CHANNEL_4};

static void lamp_pins_low(void)
{
  GPIO_InitTypeDef gpio = {0};

  __HAL_RCC_GPIOE_CLK_ENABLE();
  HAL_GPIO_WritePin(GPIOE, LAMP1_Pin | LAMP2_Pin | LAMP3_Pin | LAMP4_Pin,
                    GPIO_PIN_RESET);
  gpio.Pin = LAMP1_Pin | LAMP2_Pin | LAMP3_Pin | LAMP4_Pin;
  gpio.Mode = GPIO_MODE_OUTPUT_PP;
  gpio.Pull = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOE, &gpio);
}

static void lamp_pin_af(uint8_t channel)
{
  GPIO_InitTypeDef gpio = {0};

  gpio.Pin = lamp_pins[channel - 1u];
  gpio.Mode = GPIO_MODE_AF_PP;
  gpio.Pull = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_HIGH;
  gpio.Alternate = GPIO_AF1_TIM1;
  HAL_GPIO_Init(GPIOE, &gpio);
}

static void lamp_outputs_off(void)
{
  if (tim_ready) {
    (void)HAL_TIM_PWM_Stop(&htim1, TIM_CHANNEL_1);
    (void)HAL_TIM_PWM_Stop(&htim1, TIM_CHANNEL_2);
    (void)HAL_TIM_PWM_Stop(&htim1, TIM_CHANNEL_3);
    (void)HAL_TIM_PWM_Stop(&htim1, TIM_CHANNEL_4);
    (void)HAL_TIM_Base_Stop_IT(&htim1);
    __HAL_TIM_MOE_DISABLE(&htim1);
  }
  lamp_pins_low();
}

void lamp_hw_boot_safe(void)
{
  lamp_pins_low();
}

void lamp_hw_init(void)
{
  lamp_test_init(&lamp);
  busy_fn = 0;
  alarm_fn = 0;
  tim_ready = 1u;
  lamp_outputs_off();
}

void lamp_hw_bind_busy(uint8_t (*motors_busy)(void), uint8_t (*alarm)(void))
{
  busy_fn = motors_busy;
  alarm_fn = alarm;
}

static uint8_t motors_busy_now(void)
{
  return (busy_fn != 0) ? busy_fn() : 0u;
}

static uint8_t alarm_now(void)
{
  return (alarm_fn != 0) ? alarm_fn() : 0u;
}

int lamp_hw_start(uint8_t channel)
{
  int rc;
  uint32_t primask;

  primask = __get_PRIMASK();
  __disable_irq();
  rc = lamp_test_start(&lamp, channel, HAL_GetTick(), motors_busy_now());
  if (rc != LAMP_TEST_OK) {
    if (!primask) {
      __enable_irq();
    }
    lamp_outputs_off();
    return rc;
  }

  __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, 0u);
  __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_2, 0u);
  __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_3, 0u);
  __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_4, 0u);
  __HAL_TIM_SET_COMPARE(&htim1, lamp_channels[channel - 1u],
                        LAMP_TEST_PULSE_US);
  __HAL_TIM_SET_COUNTER(&htim1, 0u);
  lamp_pin_af(channel);
  if (HAL_TIM_PWM_Start(&htim1, lamp_channels[channel - 1u]) != HAL_OK ||
      HAL_TIM_Base_Start_IT(&htim1) != HAL_OK) {
    lamp_test_stop(&lamp, LAMP_STOP_CMD);
    lamp_outputs_off();
    if (!primask) {
      __enable_irq();
    }
    return LAMP_TEST_BAD_CHANNEL;
  }
  if (!primask) {
    __enable_irq();
  }
  return LAMP_TEST_OK;
}

void lamp_hw_stop(void)
{
  uint32_t primask = __get_PRIMASK();

  __disable_irq();
  lamp_test_stop(&lamp, LAMP_STOP_CMD);
  lamp_outputs_off();
  if (!primask) {
    __enable_irq();
  }
}

void lamp_hw_cut(void)
{
  if (lamp_test_active(&lamp)) {
    lamp_test_stop(&lamp, LAMP_STOP_ALARM);
  }
  lamp_outputs_off();
}

void lamp_hw_poll(void)
{
  uint8_t was_active = lamp_test_active(&lamp);

  lamp_test_poll(&lamp, HAL_GetTick(), motors_busy_now(), alarm_now());
  if (was_active && !lamp_test_active(&lamp)) {
    lamp_outputs_off();
  }
}

uint8_t lamp_hw_active(void)
{
  return lamp_test_active(&lamp);
}

void lamp_hw_tim_period_elapsed(TIM_HandleTypeDef *htim)
{
  uint8_t was_active;

  if (htim == 0 || htim->Instance != TIM1) {
    return;
  }
  was_active = lamp_test_active(&lamp);
  lamp_test_on_pulse(&lamp);
  if (was_active && !lamp_test_active(&lamp)) {
    lamp_outputs_off();
  }
}

void lamp_hw_print_report(void)
{
  uint8_t channel;
  uint32_t pulses;
  uint8_t reason;
  char line[80];
  int n;

  if (!lamp_test_take_report(&lamp, &channel, &pulses, &reason)) {
    return;
  }
  if (reason == LAMP_STOP_DONE) {
    n = snprintf(line, sizeof line, "lamp test %u done pulses=%lu\r\n",
                 (unsigned)channel, (unsigned long)pulses);
  } else if (reason == LAMP_STOP_MOTOR) {
    n = snprintf(line, sizeof line,
                 "lamp off: motor started pulses=%lu\r\n",
                 (unsigned long)pulses);
  } else if (reason == LAMP_STOP_ALARM) {
    n = snprintf(line, sizeof line, "lamp off: alarm pulses=%lu\r\n",
                 (unsigned long)pulses);
  } else {
    n = snprintf(line, sizeof line, "lamp stop pulses=%lu\r\n",
                 (unsigned long)pulses);
  }
  if (n > 0) {
    console_puts(line);
  }
}
