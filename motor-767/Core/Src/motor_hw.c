#include "main.h"
#include "motor_hw.h"
#include "motor_pwm.h"

#include <stdio.h>

extern TIM_HandleTypeDef htim1;
extern UART_HandleTypeDef huart3;

/* Common-anode open-drain. SET releases the pin (Hi-Z, opto off).
 * RESET sinks (opto on). Forward leaves DIR off. Swap the two levels
 * if the shaft runs the wrong way — do it only while pulses are off. */
#define DIR_LEVEL_FWD  GPIO_PIN_SET
#define DIR_LEVEL_REV  GPIO_PIN_RESET

static uint32_t timclk_hz;
static uint8_t pwm_on;
static uint16_t prog_psc;
static uint16_t prog_arr;
static uint16_t prog_ccr;

static uint32_t timer_clock_hz(void)
{
  uint32_t hclk = HAL_RCC_GetHCLKFreq();
  uint32_t pclk2 = HAL_RCC_GetPCLK2Freq();

  /* APB2 timers clock at 2 * PCLK2 when the APB2 divider is not 1. */
  if (pclk2 != hclk) {
    return pclk2 * 2u;
  }
  return pclk2;
}

static void pul_released(void)
{
  GPIO_InitTypeDef gpio = {0};

  HAL_GPIO_WritePin(PUL_GPIO_Port, PUL_Pin, GPIO_PIN_SET);
  gpio.Pin = PUL_Pin;
  gpio.Mode = GPIO_MODE_OUTPUT_OD;
  gpio.Pull = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
  HAL_GPIO_Init(PUL_GPIO_Port, &gpio);
}

static void pul_pwm_pin(void)
{
  GPIO_InitTypeDef gpio = {0};

  gpio.Pin = PUL_Pin;
  gpio.Mode = GPIO_MODE_AF_OD;
  gpio.Pull = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
  gpio.Alternate = GPIO_AF1_TIM1;
  HAL_GPIO_Init(PUL_GPIO_Port, &gpio);
}

static void dir_release(void)
{
  HAL_GPIO_WritePin(DIR_GPIO_Port, DIR_Pin, GPIO_PIN_SET);
}

static void dir_drive(motor_dir_t dir)
{
  GPIO_PinState level = (dir == MOTOR_DIR_REV) ? DIR_LEVEL_REV : DIR_LEVEL_FWD;
  HAL_GPIO_WritePin(DIR_GPIO_Port, DIR_Pin, level);
}

static void pwm_stop(void)
{
  if (!pwm_on) {
    return;
  }
  (void)HAL_TIM_PWM_Stop(&htim1, TIM_CHANNEL_1);
  pwm_on = 0u;
  /* Back to GPIO open-drain, ODR high, so the opto is off. Doing this
   * on every quiet tick would clear MODER for a couple of writes. */
  pul_released();
}

static void pwm_program(const motor_pwm_timing_t *t, uint8_t starting)
{
  uint8_t psc_changed = (t->psc != prog_psc) ? 1u : 0u;

  __HAL_TIM_SET_PRESCALER(&htim1, t->psc);
  __HAL_TIM_SET_AUTORELOAD(&htim1, t->arr);
  __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, t->ccr);

  /* Preload keeps a running period intact. Force one update only when
   * the prescaler changes, the counter is already past the new ARR
   * (it would otherwise wait for a 16-bit wrap), or the timer is
   * being started and the shadows are still empty. */
  if (starting || psc_changed || __HAL_TIM_GET_COUNTER(&htim1) > t->arr) {
    (void)HAL_TIM_GenerateEvent(&htim1, TIM_EVENTSOURCE_UPDATE);
  }

  prog_psc = t->psc;
  prog_arr = t->arr;
  prog_ccr = t->ccr;
}

static void pwm_start(const motor_pwm_timing_t *t)
{
  TIM_OC_InitTypeDef oc = {0};

  oc.OCMode = TIM_OCMODE_PWM1;
  oc.Pulse = t->ccr;
  oc.OCPolarity = TIM_OCPOLARITY_LOW; /* low = sink = opto on */
  oc.OCFastMode = TIM_OCFAST_DISABLE;
  oc.OCIdleState = TIM_OCIDLESTATE_SET; /* released if MOE drops */
  oc.OCNPolarity = TIM_OCNPOLARITY_HIGH;
  oc.OCNIdleState = TIM_OCNIDLESTATE_RESET;
  if (HAL_TIM_PWM_ConfigChannel(&htim1, &oc, TIM_CHANNEL_1) != HAL_OK) {
    Error_Handler();
  }

  pwm_program(t, 1u);
  pul_pwm_pin();
  if (HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1) != HAL_OK) {
    Error_Handler();
  }
  pwm_on = 1u;
}

void motor_hw_init(const motor_cycle_t *cycle)
{
  char line[96];
  int n;

  timclk_hz = timer_clock_hz();
  pwm_on = 0u;
  pul_released();
  dir_release();
  HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(LD3_GPIO_Port, LD3_Pin, GPIO_PIN_RESET);

  n = snprintf(line, sizeof line,
               "\r\nmotor-767 blinky  TIMCLK %lu Hz  %lu ppr  target %lu Hz\r\n",
               (unsigned long)timclk_hz,
               (unsigned long)cycle->cfg.pulses_per_rev,
               (unsigned long)cycle->cfg.target_step_hz);
  if (n > 0) {
    (void)HAL_UART_Transmit(&huart3, (uint8_t *)line, (uint16_t)n, 50);
  }
}

uint8_t motor_hw_button_down(void)
{
  return (HAL_GPIO_ReadPin(B1_GPIO_Port, B1_Pin) == GPIO_PIN_SET) ? 1u : 0u;
}

uint8_t motor_hw_alarm_high(void)
{
  return (HAL_GPIO_ReadPin(ALM_GPIO_Port, ALM_Pin) == GPIO_PIN_SET) ? 1u : 0u;
}

void motor_hw_apply(const motor_cycle_t *cycle)
{
  /* Direction changes only while the pulse pin is released. The state
   * machine already waited dir_setup_ms (and the whole pause) first. */
  if (!cycle->pulses_enabled) {
    if (cycle->dir_asserted) {
      dir_drive(cycle->dir);
    } else {
      dir_release();
    }
  }

  if (!cycle->pulses_enabled) {
    pwm_stop();
  } else {
    motor_pwm_timing_t timing;
    if (motor_pwm_timing(timclk_hz, cycle->step_hz, MOTOR_MIN_PULSE_US, &timing) != 0) {
      pwm_stop();
    } else if (!pwm_on) {
      pwm_start(&timing);
    } else if (timing.psc != prog_psc || timing.arr != prog_arr || timing.ccr != prog_ccr) {
      pwm_program(&timing, 0u);
    }
  }

  HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, cycle->running ? GPIO_PIN_SET : GPIO_PIN_RESET);
  HAL_GPIO_WritePin(LD3_GPIO_Port, LD3_Pin, cycle->fault_latched ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

void motor_hw_heartbeat(uint32_t now_ms)
{
  GPIO_PinState on = ((now_ms / 500u) & 1u) ? GPIO_PIN_SET : GPIO_PIN_RESET;
  HAL_GPIO_WritePin(LD1_GPIO_Port, LD1_Pin, on);
}

void motor_hw_log(const motor_cycle_t *cycle, uint32_t now_ms)
{
  static uint8_t inited;
  static motor_phase_t prev_phase;
  static motor_dir_t prev_dir;
  static uint8_t prev_fault;
  static uint32_t last_ms;
  char line[120];
  uint32_t rpm;
  int n;
  int changed;

  changed = (!inited || cycle->phase != prev_phase || cycle->dir != prev_dir ||
             cycle->fault_latched != prev_fault) ? 1 : 0;
  if (!changed && (uint32_t)(now_ms - last_ms) < 250u) {
    return;
  }

  rpm = motor_hz_to_rpm_x100(cycle->step_hz, cycle->cfg.pulses_per_rev);
  n = snprintf(line, sizeof line,
               "%-9s dir=%s hz=%4lu rpm=%2lu.%02lu alm=%u fault=%u\r\n",
               motor_cycle_phase_name(cycle->phase),
               (cycle->dir == MOTOR_DIR_REV) ? "REV" : "FWD",
               (unsigned long)cycle->step_hz,
               (unsigned long)(rpm / 100u),
               (unsigned long)(rpm % 100u),
               (unsigned)cycle->alarm,
               (unsigned)cycle->fault_latched);
  if (n > 0) {
    (void)HAL_UART_Transmit(&huart3, (uint8_t *)line, (uint16_t)n, 50);
  }

  inited = 1u;
  prev_phase = cycle->phase;
  prev_dir = cycle->dir;
  prev_fault = cycle->fault_latched;
  last_ms = now_ms;
}
