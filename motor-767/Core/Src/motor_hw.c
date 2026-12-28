#include "main.h"
#include "console.h"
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
static volatile uint32_t hw_pulses;
static volatile uint32_t hw_budget;
static volatile int32_t hw_pos;
static volatile uint8_t hw_cut;
static volatile uint8_t hw_blank;
static volatile uint8_t hw_step_done;
static volatile motor_dir_t hw_dir;
static uint8_t budget_armed;
static uint8_t log_buf[180];
static IWDG_HandleTypeDef hiwdg;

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
  hw_dir = dir;
  HAL_GPIO_WritePin(DIR_GPIO_Port, DIR_Pin, level);
}

static void pwm_blank_next(void)
{
  /* Preloaded CCR 0: the period after the last budget pulse has no
   * active phase, so cutting MOE at that update cannot leave a runt. */
  __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, 0u);
  hw_blank = 1u;
}

static void pwm_stop(void)
{
  if (!pwm_on && !hw_cut) {
    return;
  }
  __HAL_TIM_DISABLE_IT(&htim1, TIM_IT_UPDATE);
  (void)HAL_TIM_PWM_Stop(&htim1, TIM_CHANNEL_1);
  __HAL_TIM_MOE_DISABLE_UNCONDITIONALLY(&htim1);
  pwm_on = 0u;
  hw_cut = 0u;
  hw_blank = 0u;
  /* Back to GPIO open-drain, ODR high, so the opto is off. Doing this
   * on every quiet tick would clear MODER for a couple of writes. */
  pul_released();
}

static void pwm_program(const motor_pwm_timing_t *t, uint8_t starting)
{
  uint16_t ccr = hw_blank ? 0u : t->ccr;

  __HAL_TIM_SET_PRESCALER(&htim1, t->psc);
  __HAL_TIM_SET_AUTORELOAD(&htim1, t->arr);
  __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, ccr);

  /* ARR and CCR are preloaded. A forced update while the timer is
   * running restarts the period, which starts an uncounted pulse.
   * Load the shadows only when the timer is being started. */
  if (starting) {
    __HAL_TIM_DISABLE_IT(&htim1, TIM_IT_UPDATE);
    (void)HAL_TIM_GenerateEvent(&htim1, TIM_EVENTSOURCE_UPDATE);
    __HAL_TIM_CLEAR_FLAG(&htim1, TIM_FLAG_UPDATE);
  }

  prog_psc = t->psc;
  prog_arr = t->arr;
  prog_ccr = ccr;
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
  __HAL_TIM_ENABLE_OCxPRELOAD(&htim1, TIM_CHANNEL_1);

  pwm_program(t, 1u);
  pul_pwm_pin();
  if (HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1) != HAL_OK) {
    Error_Handler();
  }
  __HAL_TIM_CLEAR_FLAG(&htim1, TIM_FLAG_UPDATE);
  HAL_NVIC_SetPriority(TIM1_UP_TIM10_IRQn, 6, 0);
  HAL_NVIC_EnableIRQ(TIM1_UP_TIM10_IRQn);
  __HAL_TIM_ENABLE_IT(&htim1, TIM_IT_UPDATE);
  pwm_on = 1u;
  if (hw_budget == 1u) {
    pwm_blank_next();
  }
}

void motor_hw_init(void)
{
  char line[96];
  int n;

  timclk_hz = timer_clock_hz();
  pwm_on = 0u;
  hw_pos = 0;
  hw_dir = MOTOR_DIR_FWD;
  pul_released();
  dir_release();
  HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(LD3_GPIO_Port, LD3_Pin, GPIO_PIN_RESET);

  n = snprintf(line, sizeof line,
               "\r\nmotor-767 panel link  TIMCLK %lu Hz  UART4 115200  %u ppr\r\n",
               (unsigned long)timclk_hz,
               (unsigned)MOTOR_PULSES_PER_REV);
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

int32_t motor_hw_pulse_pos(void)
{
  return hw_pos;
}

uint32_t motor_hw_step_pulses(void)
{
  return hw_pulses;
}

uint8_t motor_hw_step_done(void)
{
  return hw_step_done;
}

void motor_hw_tim_period_elapsed(TIM_HandleTypeDef *htim)
{
  if (htim->Instance != TIM1 || !pwm_on) {
    return;
  }
  hw_pulses++;
  if (hw_dir == MOTOR_DIR_REV) {
    hw_pos--;
  } else {
    hw_pos++;
  }
  if (hw_budget != 0u && hw_pulses + 1u == hw_budget) {
    pwm_blank_next();
  }
  if (hw_budget != 0u && hw_pulses >= hw_budget) {
    __HAL_TIM_MOE_DISABLE_UNCONDITIONALLY(&htim1);
    hw_cut = 1u;
    hw_step_done = 1u;
  }
}

void motor_hw_emergency_stop(void)
{
  if (htim1.Instance == TIM1) {
    __HAL_TIM_MOE_DISABLE_UNCONDITIONALLY(&htim1);
    __HAL_TIM_DISABLE(&htim1);
  }
  HAL_GPIO_WritePin(PUL_GPIO_Port, PUL_Pin, GPIO_PIN_SET);
  HAL_GPIO_WritePin(DIR_GPIO_Port, DIR_Pin, GPIO_PIN_SET);
  pwm_on = 0u;
  hw_cut = 0u;
  hw_blank = 0u;
}

void motor_hw_assert_failed(void)
{
  motor_hw_emergency_stop();
  __disable_irq();
  for (;;) {
  }
}

void motor_hw_watchdog_init(void)
{
  /* LSI 32 kHz, prescaler 32, reload 99: (99+1)*32/32000 = 100 ms. */
  hiwdg.Instance = IWDG;
  hiwdg.Init.Prescaler = IWDG_PRESCALER_32;
  hiwdg.Init.Reload = 99u;
  hiwdg.Init.Window = IWDG_WINDOW_DISABLE;
  if (HAL_IWDG_Init(&hiwdg) != HAL_OK) {
    Error_Handler();
  }
}

void motor_hw_watchdog_refresh(void)
{
  (void)HAL_IWDG_Refresh(&hiwdg);
}

void motor_hw_apply(const panel_motor_t *motor)
{
  uint8_t want_pulses = motor->pulses_enabled;
  uint32_t hz = motor->step_hz;

  if (hw_cut) {
    pwm_stop();
  }

  if (!motor->step_active) {
    hw_budget = 0u;
    budget_armed = 0u;
    hw_step_done = 0u;
    hw_pulses = 0u;
  }

  /* A STEP stays on TIM1 until the update IRQ hits the budget, even if
   * the software ramp has already reached the floor. */
  if (motor->step_active && budget_armed && !hw_step_done && !hw_cut) {
    want_pulses = 1u;
    if (hz < MOTOR_MIN_STEP_HZ) {
      hz = MOTOR_MIN_STEP_HZ;
    }
  }
  if (hw_step_done || hw_cut) {
    want_pulses = 0u;
  }

  /* Direction is changed only while the controller is holding pulses
   * off (DIR_SETUP, at least 1 ms, which covers the drive's 5 us). */
  if (!want_pulses) {
    if (motor->dir_asserted) {
      dir_drive(motor->dir);
    } else {
      dir_release();
    }
    pwm_stop();
  } else {
    motor_pwm_timing_t timing;
    if (motor_pwm_1mhz_timing(timclk_hz, hz, &timing) != 0) {
      pwm_stop();
    } else if (!pwm_on) {
      if (motor->step_active && motor->step_goal > 0u && !budget_armed) {
        hw_pulses = 0u;
        hw_budget = motor->step_goal;
        budget_armed = 1u;
        hw_step_done = 0u;
        hw_blank = 0u;
      }
      pwm_start(&timing);
    } else if (timing.psc != prog_psc || timing.arr != prog_arr ||
               (hw_blank ? (prog_ccr != 0u) : (timing.ccr != prog_ccr))) {
      pwm_program(&timing, 0u);
    }
  }

  HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin,
                    want_pulses ? GPIO_PIN_SET : GPIO_PIN_RESET);
  HAL_GPIO_WritePin(LD3_GPIO_Port, LD3_Pin,
                    motor->fault_latched ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

void motor_hw_heartbeat(uint32_t now_ms, uint8_t link_alive)
{
  uint32_t half = link_alive ? 100u : 500u;
  GPIO_PinState on = ((now_ms / half) & 1u) ? GPIO_PIN_SET : GPIO_PIN_RESET;
  HAL_GPIO_WritePin(LD1_GPIO_Port, LD1_Pin, on);
}

void motor_hw_log(const panel_motor_t *motor, uint32_t now_ms, uint32_t rx_drop, uint32_t rx_err)
{
  static uint32_t last_ms;
  static uint8_t inited;
  uint32_t rpm;
  int n;

  if (huart3.gState != HAL_UART_STATE_READY) {
    return;
  }
  if (console_streaming()) {
    return;
  }
  if (inited && (uint32_t)(now_ms - last_ms) < 250u) {
    return;
  }

  rpm = motor_hz_to_rpm_x100(motor->step_hz, MOTOR_PULSES_PER_REV);
  n = snprintf((char *)log_buf, sizeof log_buf,
               "%-4s %-8s dir=%s hz=%5lu rpm=%3lu.%02lu frame=%ld tension=%u lamp=%u alm=%u fault=%u drop=%lu err=%lu\r\n",
               motor->link_alive ? "LINK" : "WAIT",
               panel_motor_transport_name(motor->transport),
               (motor->dir == MOTOR_DIR_REV) ? "REV" : "FWD",
               (unsigned long)motor->step_hz,
               (unsigned long)(rpm / 100u),
               (unsigned long)(rpm % 100u),
               (long)motor->frame,
               (unsigned)motor->tension_taut,
               (unsigned)motor->lamp,
               (unsigned)motor->alarm,
               (unsigned)motor->fault_latched,
               (unsigned long)rx_drop,
               (unsigned long)rx_err);
  if (n > 0) {
    (void)HAL_UART_Transmit_IT(&huart3, log_buf, (uint16_t)n);
  }

  inited = 1u;
  last_ms = now_ms;
}
