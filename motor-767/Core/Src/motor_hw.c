#include "main.h"
#include "console.h"
#include "lamp_hw.h"
#include "motor_hw.h"
#include "motor_pwm.h"
#include "reel_config.h"

#include <stdio.h>

extern TIM_HandleTypeDef htim13;
extern TIM_HandleTypeDef htim14;
extern UART_HandleTypeDef huart3;

static uint32_t tim13clk_hz;
static uint32_t tim14clk_hz;
static uint8_t pwm_on;
static uint8_t pwm1_on;
static uint8_t pwm2_on;
static uint16_t prog_psc;
static uint16_t prog_arr;
static uint16_t prog_ccr;
static uint16_t prog2_psc;
static uint16_t prog2_arr;
static uint16_t prog2_ccr;
static volatile uint32_t hw_pulses;
static volatile uint32_t hw_budget;
static volatile int32_t hw_pos;
static volatile uint8_t hw_cut;
static volatile uint8_t hw_blank;
static volatile uint8_t hw_step_done;
static volatile motor_dir_t hw_dir;
static uint8_t budget_armed;
static uint8_t log_buf[220];
static IWDG_HandleTypeDef hiwdg;

static uint32_t timer_clock_hz(int apb2)
{
  uint32_t hclk = HAL_RCC_GetHCLKFreq();
  uint32_t pclk = apb2 ? HAL_RCC_GetPCLK2Freq() : HAL_RCC_GetPCLK1Freq();

  /* APB timers clock at 2 * PCLK when the APB divider is not 1. */
  if (pclk != hclk) {
    return pclk * 2u;
  }
  return pclk;
}

static GPIO_PinState opposite(GPIO_PinState level)
{
  return (level == GPIO_PIN_SET) ? GPIO_PIN_RESET : GPIO_PIN_SET;
}

static uint8_t reel_wants_ccw(uint8_t wind, motor_dir_t film_dir)
{
  uint8_t forward = (film_dir != MOTOR_DIR_REV) ? 1u : 0u;
  uint8_t a_wind = (wind != REEL_WIND_B) ? 1u : 0u;

  /* Forward + A, or reverse + B, is counterclockwise from the front. */
  return (forward == a_wind) ? 1u : 0u;
}

static void pul_released_pin(GPIO_TypeDef *port, uint16_t pin)
{
  GPIO_InitTypeDef gpio = {0};

  HAL_GPIO_WritePin(port, pin, GPIO_PIN_SET);
  gpio.Pin = pin;
  gpio.Mode = GPIO_MODE_OUTPUT_OD;
  gpio.Pull = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
  HAL_GPIO_Init(port, &gpio);
}

static void pul_pwm_pin(GPIO_TypeDef *port, uint16_t pin, uint8_t alternate)
{
  GPIO_InitTypeDef gpio = {0};

  gpio.Pin = pin;
  gpio.Mode = GPIO_MODE_AF_OD;
  gpio.Pull = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
  gpio.Alternate = alternate;
  HAL_GPIO_Init(port, &gpio);
}

static void dir_release_both(void)
{
  HAL_GPIO_WritePin(DIR_GPIO_Port, DIR_Pin, GPIO_PIN_SET);
  HAL_GPIO_WritePin(DIR2_GPIO_Port, DIR2_Pin, GPIO_PIN_SET);
}

static void dir_drive(const panel_motor_t *motor)
{
  GPIO_PinState reel1_ccw = REEL1_DIR_CCW_LEVEL;
  GPIO_PinState reel2_ccw = REEL2_DIR_CCW_LEVEL;
  GPIO_PinState reel1 = reel_wants_ccw(motor->feed_wind, motor->dir)
                            ? reel1_ccw
                            : opposite(reel1_ccw);
  GPIO_PinState reel2 = reel_wants_ccw(motor->takeup_wind, motor->dir)
                            ? reel2_ccw
                            : opposite(reel2_ccw);

  hw_dir = motor->dir;
  HAL_GPIO_WritePin(DIR_GPIO_Port, DIR_Pin, reel1);
  HAL_GPIO_WritePin(DIR2_GPIO_Port, DIR2_Pin, reel2);
}

static void pwm_blank_next(void)
{
  /* Preloaded CCR 0: the period after the last budget pulse has no
   * active phase, so cutting the outputs at that update cannot leave a runt. */
  __HAL_TIM_SET_COMPARE(&htim13, TIM_CHANNEL_1, 0u);
  __HAL_TIM_SET_COMPARE(&htim14, TIM_CHANNEL_1, 0u);
  hw_blank = 1u;
}

static void pwm_stop_reel1(void)
{
  if (!pwm1_on && !hw_cut) {
    return;
  }
  __HAL_TIM_DISABLE_IT(&htim13, TIM_IT_UPDATE);
  (void)HAL_TIM_PWM_Stop(&htim13, TIM_CHANNEL_1);
  pwm1_on = 0u;
  pul_released_pin(PUL_GPIO_Port, PUL_Pin);
  /* Reel 2 may still be running. Hand the pulse count to TIM14. */
  if (pwm2_on) {
    __HAL_TIM_CLEAR_FLAG(&htim14, TIM_FLAG_UPDATE);
    HAL_NVIC_SetPriority(TIM8_TRG_COM_TIM14_IRQn, 6, 0);
    HAL_NVIC_EnableIRQ(TIM8_TRG_COM_TIM14_IRQn);
    __HAL_TIM_ENABLE_IT(&htim14, TIM_IT_UPDATE);
  }
}

static void pwm_stop_reel2(void)
{
  if (!pwm2_on) {
    return;
  }
  __HAL_TIM_DISABLE_IT(&htim14, TIM_IT_UPDATE);
  (void)HAL_TIM_PWM_Stop(&htim14, TIM_CHANNEL_1);
  pwm2_on = 0u;
  pul_released_pin(PUL2_GPIO_Port, PUL2_Pin);
}

static void pwm_stop(void)
{
  if (!pwm_on && !pwm1_on && !pwm2_on && !hw_cut) {
    return;
  }
  pwm_stop_reel1();
  pwm_stop_reel2();
  pwm_on = 0u;
  hw_cut = 0u;
  hw_blank = 0u;
}

static void pwm_program_one(TIM_HandleTypeDef *htim, const motor_pwm_timing_t *t,
                            uint16_t *psc, uint16_t *arr, uint16_t *ccr_out,
                            uint8_t starting)
{
  uint16_t ccr = hw_blank ? 0u : t->ccr;

  __HAL_TIM_SET_PRESCALER(htim, t->psc);
  __HAL_TIM_SET_AUTORELOAD(htim, t->arr);
  __HAL_TIM_SET_COMPARE(htim, TIM_CHANNEL_1, ccr);

  if (starting) {
    (void)HAL_TIM_GenerateEvent(htim, TIM_EVENTSOURCE_UPDATE);
    __HAL_TIM_CLEAR_FLAG(htim, TIM_FLAG_UPDATE);
  }

  *psc = t->psc;
  *arr = t->arr;
  *ccr_out = ccr;
}

static void pwm_config_channel(TIM_HandleTypeDef *htim, uint16_t pulse)
{
  TIM_OC_InitTypeDef oc = {0};

  oc.OCMode = TIM_OCMODE_PWM1;
  oc.Pulse = pulse;
  oc.OCPolarity = TIM_OCPOLARITY_LOW; /* low = sink = opto on */
  oc.OCFastMode = TIM_OCFAST_DISABLE;
  oc.OCIdleState = TIM_OCIDLESTATE_SET;
  oc.OCNPolarity = TIM_OCNPOLARITY_HIGH;
  oc.OCNIdleState = TIM_OCNIDLESTATE_RESET;
  if (HAL_TIM_PWM_ConfigChannel(htim, &oc, TIM_CHANNEL_1) != HAL_OK) {
    Error_Handler();
  }
  __HAL_TIM_ENABLE_OCxPRELOAD(htim, TIM_CHANNEL_1);
}

static void pwm_start_reel1(const motor_pwm_timing_t *t1)
{
  if (pwm1_on) {
    return;
  }
  pwm_config_channel(&htim13, t1->ccr);
  pwm_program_one(&htim13, t1, &prog_psc, &prog_arr, &prog_ccr, 1u);
  pul_pwm_pin(PUL_GPIO_Port, PUL_Pin, GPIO_AF9_TIM13);
  if (HAL_TIM_PWM_Start(&htim13, TIM_CHANNEL_1) != HAL_OK) {
    Error_Handler();
  }
  __HAL_TIM_CLEAR_FLAG(&htim13, TIM_FLAG_UPDATE);
  HAL_NVIC_SetPriority(TIM8_UP_TIM13_IRQn, 6, 0);
  HAL_NVIC_EnableIRQ(TIM8_UP_TIM13_IRQn);
  __HAL_TIM_ENABLE_IT(&htim13, TIM_IT_UPDATE);
  pwm1_on = 1u;
  /* TIM13 owns the pulse count while it runs. */
  __HAL_TIM_DISABLE_IT(&htim14, TIM_IT_UPDATE);
}

static void pwm_start_reel2(const motor_pwm_timing_t *t2)
{
  if (pwm2_on) {
    return;
  }
  pwm_config_channel(&htim14, t2->ccr);
  pwm_program_one(&htim14, t2, &prog2_psc, &prog2_arr, &prog2_ccr, 1u);
  pul_pwm_pin(PUL2_GPIO_Port, PUL2_Pin, GPIO_AF9_TIM14);
  if (HAL_TIM_PWM_Start(&htim14, TIM_CHANNEL_1) != HAL_OK) {
    Error_Handler();
  }
  /* Reel 2 counts the STEP budget only while Reel 1 is stopped. */
  if (!pwm1_on) {
    __HAL_TIM_CLEAR_FLAG(&htim14, TIM_FLAG_UPDATE);
    HAL_NVIC_SetPriority(TIM8_TRG_COM_TIM14_IRQn, 6, 0);
    HAL_NVIC_EnableIRQ(TIM8_TRG_COM_TIM14_IRQn);
    __HAL_TIM_ENABLE_IT(&htim14, TIM_IT_UPDATE);
  }
  pwm2_on = 1u;
}

void motor_hw_init(void)
{
  char line[96];
  int n;

  /* TIM13 and TIM14 are both APB1 timers at 108 MHz. */
  tim13clk_hz = timer_clock_hz(0);
  tim14clk_hz = timer_clock_hz(0);
  pwm_on = 0u;
  pwm1_on = 0u;
  pwm2_on = 0u;
  hw_pos = 0;
  hw_dir = MOTOR_DIR_FWD;
  pul_released_pin(PUL_GPIO_Port, PUL_Pin);
  pul_released_pin(PUL2_GPIO_Port, PUL2_Pin);
  dir_release_both();
  HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(LD3_GPIO_Port, LD3_Pin, GPIO_PIN_RESET);

  n = snprintf(line, sizeof line,
               "\r\nmotor-767 panel link  TIMCLK %lu Hz  UART4 115200  %u ppr\r\n",
               (unsigned long)tim13clk_hz,
               (unsigned)MOTOR_PULSES_PER_REV);
  if (n > 0) {
    (void)HAL_UART_Transmit(&huart3, (uint8_t *)line, (uint16_t)n, 50);
  }
}

uint8_t motor_hw_button_down(void)
{
  return (HAL_GPIO_ReadPin(B1_GPIO_Port, B1_Pin) == GPIO_PIN_SET) ? 1u : 0u;
}

uint8_t motor_hw_alarm1_high(void)
{
  return (HAL_GPIO_ReadPin(ALM_GPIO_Port, ALM_Pin) == GPIO_PIN_SET) ? 1u : 0u;
}

uint8_t motor_hw_alarm2_high(void)
{
  return (HAL_GPIO_ReadPin(ALM2_GPIO_Port, ALM2_Pin) == GPIO_PIN_SET) ? 1u : 0u;
}

uint8_t motor_hw_alarm_high(void)
{
  return (motor_hw_alarm1_high() || motor_hw_alarm2_high()) ? 1u : 0u;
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
  uint8_t from_reel1 = (htim->Instance == TIM13 && pwm1_on) ? 1u : 0u;
  uint8_t from_reel2 = (htim->Instance == TIM14 && pwm2_on && !pwm1_on) ? 1u : 0u;

  if (!from_reel1 && !from_reel2) {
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
    if (pwm1_on) {
      (void)HAL_TIM_PWM_Stop(&htim13, TIM_CHANNEL_1);
    }
    if (pwm2_on) {
      (void)HAL_TIM_PWM_Stop(&htim14, TIM_CHANNEL_1);
    }
    hw_cut = 1u;
    hw_step_done = 1u;
  }
}

void motor_hw_emergency_stop(void)
{
  lamp_hw_cut();
  if (htim13.Instance == TIM13) {
    __HAL_TIM_DISABLE(&htim13);
  }
  if (htim14.Instance == TIM14) {
    __HAL_TIM_DISABLE(&htim14);
  }
  HAL_GPIO_WritePin(PUL_GPIO_Port, PUL_Pin, GPIO_PIN_SET);
  HAL_GPIO_WritePin(PUL2_GPIO_Port, PUL2_Pin, GPIO_PIN_SET);
  HAL_GPIO_WritePin(DIR_GPIO_Port, DIR_Pin, GPIO_PIN_SET);
  HAL_GPIO_WritePin(DIR2_GPIO_Port, DIR2_Pin, GPIO_PIN_SET);
  pwm_on = 0u;
  pwm1_on = 0u;
  pwm2_on = 0u;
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
  uint8_t want1 = motor->reel1_pulses;
  uint8_t want2 = motor->reel2_pulses;
  uint32_t hz = motor->step_hz;

  if (lamp_hw_active()) {
    want1 = 0u;
    want2 = 0u;
  }

  if (hw_cut) {
    pwm_stop();
  }

  if (!motor->step_active) {
    hw_budget = 0u;
    budget_armed = 0u;
    hw_step_done = 0u;
    hw_pulses = 0u;
  }

  /* A STEP stays on the running reel's timer until the budget IRQ. */
  if (motor->step_active && budget_armed && !hw_step_done && !hw_cut) {
    if (!motor->lat1) {
      want1 = 1u;
    }
    if (!motor->lat2) {
      want2 = 1u;
    }
    if (hz < MOTOR_MIN_STEP_HZ) {
      hz = MOTOR_MIN_STEP_HZ;
    }
  }
  if (hw_step_done || hw_cut) {
    want1 = 0u;
    want2 = 0u;
  }

  /* Direction is changed only while that reel's pulses are held off. */
  if (motor->dir_asserted) {
    dir_drive(motor);
  } else {
    dir_release_both();
  }

  if (!want1 && pwm1_on) {
    pwm_stop_reel1();
  }
  if (!want2 && pwm2_on) {
    pwm_stop_reel2();
  }
  if (!want1 && !want2) {
    pwm_on = 0u;
    hw_blank = 0u;
  } else {
    motor_pwm_timing_t timing1;
    motor_pwm_timing_t timing2;
    if (motor_pwm_1mhz_timing(tim13clk_hz, hz, &timing1) != 0 ||
        motor_pwm_1mhz_timing(tim14clk_hz, hz, &timing2) != 0) {
      pwm_stop();
    } else {
      if (motor->step_active && motor->step_goal > 0u && !budget_armed &&
          !pwm1_on && !pwm2_on) {
        hw_pulses = 0u;
        hw_budget = motor->step_goal;
        budget_armed = 1u;
        hw_step_done = 0u;
        hw_blank = 0u;
      }
      if (want1 && !pwm1_on) {
        pwm_start_reel1(&timing1);
      } else if (want1 && pwm1_on &&
                 (timing1.psc != prog_psc || timing1.arr != prog_arr ||
                  (hw_blank ? (prog_ccr != 0u) : (timing1.ccr != prog_ccr)))) {
        pwm_program_one(&htim13, &timing1, &prog_psc, &prog_arr, &prog_ccr, 0u);
      }
      if (want2 && !pwm2_on) {
        pwm_start_reel2(&timing2);
      } else if (want2 && pwm2_on &&
                 (timing2.psc != prog2_psc || timing2.arr != prog2_arr ||
                  (hw_blank ? (prog2_ccr != 0u) : (timing2.ccr != prog2_ccr)))) {
        pwm_program_one(&htim14, &timing2, &prog2_psc, &prog2_arr, &prog2_ccr, 0u);
      }
      pwm_on = (pwm1_on || pwm2_on) ? 1u : 0u;
      if (hw_budget == 1u && !hw_blank) {
        pwm_blank_next();
      }
    }
  }

  HAL_GPIO_WritePin(LD3_GPIO_Port, LD3_Pin,
                    motor->lat1 ? GPIO_PIN_SET : GPIO_PIN_RESET);
  HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin,
                    motor->lat2 ? GPIO_PIN_SET : GPIO_PIN_RESET);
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
               "%-4s %-8s dir=%s hz=%5lu rpm=%3lu.%02lu frame=%ld tension=%u lamp=%u alm=%u fault=%u drop=%lu err=%lu wind=%s alm1=%u alm2=%u lat1=%u lat2=%u acfg=%s\r\n",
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
               (unsigned long)rx_err,
               panel_motor_wind_text(motor),
               (unsigned)motor->alarm1,
               (unsigned)motor->alarm2,
               (unsigned)motor->lat1,
               (unsigned)motor->lat2,
               panel_motor_alarm_cfg_text(motor));
  if (n > 0) {
    (void)HAL_UART_Transmit_IT(&huart3, log_buf, (uint16_t)n);
  }

  inited = 1u;
  last_ms = now_ms;
}
