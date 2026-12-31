/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : NUCLEO-F767ZI panel-link motor control for the iSV57T-180S
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */

#include "main.h"

#include "console.h"
#include "encoder_quad.h"
#include "motor_hw.h"
#include "panel_link.h"
#include "panel_motor.h"

TIM_HandleTypeDef htim1;
TIM_HandleTypeDef htim3;
TIM_HandleTypeDef htim4;
TIM_HandleTypeDef htim8;
TIM_HandleTypeDef htim14;
UART_HandleTypeDef huart3;
UART_HandleTypeDef huart4;

static uint8_t pins_ready;

static void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_TIM1_Init(void);
static void MX_TIM3_Init(void);
static void MX_TIM4_Init(void);
static void MX_TIM8_Init(void);
static void MX_TIM14_Init(void);
static void MX_USART3_UART_Init(void);
static void MX_UART4_Init(void);

int main(void)
{
  panel_motor_t motor;
  uint32_t last_ms;

  SCB_EnableICache();
  SCB_EnableDCache();

  HAL_Init();
  SystemClock_Config();

  MX_GPIO_Init();
  MX_USART3_UART_Init();
  MX_UART4_Init();
  MX_TIM1_Init();
  MX_TIM3_Init();
  MX_TIM4_Init();
  MX_TIM8_Init();
  MX_TIM14_Init();
  __HAL_DBGMCU_FREEZE_TIM1();
  __HAL_DBGMCU_FREEZE_TIM3();
  __HAL_DBGMCU_FREEZE_TIM4();
  __HAL_DBGMCU_FREEZE_TIM8();
  __HAL_DBGMCU_FREEZE_TIM14();
  __HAL_DBGMCU_FREEZE_IWDG();

  /* USER CODE BEGIN 2 */
  panel_motor_init(&motor);
  /* Boots stopped: TIM1 is not started, PE9 and PF13 are Hi-Z. */
  motor_hw_init();
  encoder_quad_init();
  console_init();
  console_bind_motor(&motor);
  motor_hw_watchdog_init();
  panel_link_start();
  last_ms = HAL_GetTick();
  /* USER CODE END 2 */

  while (1) {
    /* USER CODE BEGIN 3 */
    uint32_t now = HAL_GetTick();
    uint32_t steps = now - last_ms;
    uint8_t telem[24];
    uint8_t telem_n;

    panel_link_poll();
    panel_motor_hw_sync(&motor, motor_hw_pulse_pos(), motor_hw_step_pulses(),
                        motor_hw_step_done());
    panel_link_drain(&motor);
    encoder_quad_poll();
    motor_hw_watchdog_refresh();
    console_poll();
    motor_hw_watchdog_refresh();

    /* A log line is a few milliseconds. Catch up, but don't run away
     * if the debugger halted the core. */
    if (steps > 50u) {
      last_ms = now - 50u;
      steps = 50u;
    }

    while (steps > 0u) {
      last_ms++;
      steps--;
      panel_motor_tick_alarms(&motor, motor_hw_button_down(),
                              motor_hw_alarm1_high(), motor_hw_alarm2_high());
      motor_hw_apply(&motor);
      panel_motor_hw_sync(&motor, motor_hw_pulse_pos(), motor_hw_step_pulses(),
                          motor_hw_step_done());
      encoder_quad_poll();
    }
    motor_hw_log(&motor, now, panel_link_drops(), panel_link_errors());
    motor_hw_heartbeat(now, motor.link_alive);

    if (motor.telem_due) {
      motor.telem_due = 0u;
      telem_n = panel_motor_encode_telemetry(&motor, telem, (uint8_t)sizeof telem);
      if (telem_n > 0u) {
        panel_link_send(telem, telem_n);
      }
    }
    if (motor.wind_ack_due) {
      uint8_t ack[12];
      uint8_t ack_n;

      motor.wind_ack_due = 0u;
      ack_n = panel_motor_encode_wind_ack(&motor, ack, (uint8_t)sizeof ack);
      if (ack_n > 0u) {
        panel_link_send(ack, ack_n);
      }
    }
    /* USER CODE END 3 */
  }
}

void SystemClock_Config(void)
{
  RCC_OscInitTypeDef osc = {0};
  RCC_ClkInitTypeDef clk = {0};

  /* 216 MHz from the 8 MHz ST-LINK MCO (HSE bypass). Overdrive is
   * required above 180 MHz. APB2 /2 makes TIM1's clock 216 MHz. */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  osc.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  osc.HSEState = RCC_HSE_BYPASS;
  osc.PLL.PLLState = RCC_PLL_ON;
  osc.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  osc.PLL.PLLM = 4;
  osc.PLL.PLLN = 216;
  osc.PLL.PLLP = RCC_PLLP_DIV2;
  osc.PLL.PLLQ = 9;
  if (HAL_RCC_OscConfig(&osc) != HAL_OK) {
    Error_Handler();
  }

  if (HAL_PWREx_EnableOverDrive() != HAL_OK) {
    Error_Handler();
  }

  clk.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK |
                  RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
  clk.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  clk.AHBCLKDivider = RCC_SYSCLK_DIV1;
  clk.APB1CLKDivider = RCC_HCLK_DIV4;
  clk.APB2CLKDivider = RCC_HCLK_DIV2;
  if (HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_7) != HAL_OK) {
    Error_Handler();
  }
}

static void MX_TIM3_Init(void)
{
  TIM_Encoder_InitTypeDef enc = {0};
  TIM_MasterConfigTypeDef master = {0};

  /* TIM3 is on APB1. With APB1 /4 the timer clock is 108 MHz.
   * Encoder Mode TI12 is 4x quadrature: both edges of TI1 and TI2.
   * IC filter 4 is fDTS/2, N=6. At 108 MHz that is about 111 ns, so a
   * 500 kHz pulse train is far below the filter cutoff. */
  htim3.Instance = TIM3;
  htim3.Init.Prescaler = 0;
  htim3.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim3.Init.Period = 65535;
  htim3.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim3.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  enc.EncoderMode = TIM_ENCODERMODE_TI12;
  enc.IC1Polarity = TIM_ICPOLARITY_RISING;
  enc.IC1Selection = TIM_ICSELECTION_DIRECTTI;
  enc.IC1Prescaler = TIM_ICPSC_DIV1;
  enc.IC1Filter = 4;
  enc.IC2Polarity = TIM_ICPOLARITY_RISING;
  enc.IC2Selection = TIM_ICSELECTION_DIRECTTI;
  enc.IC2Prescaler = TIM_ICPSC_DIV1;
  enc.IC2Filter = 4;
  if (HAL_TIM_Encoder_Init(&htim3, &enc) != HAL_OK) {
    Error_Handler();
  }

  master.MasterOutputTrigger = TIM_TRGO_RESET;
  master.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim3, &master) != HAL_OK) {
    Error_Handler();
  }
}

static void MX_TIM4_Init(void)
{
  TIM_Encoder_InitTypeDef enc = {0};
  TIM_MasterConfigTypeDef master = {0};

  /* TIM4 is on APB1, 108 MHz. Same TI12 / filter 4 setup as TIM3. */
  htim4.Instance = TIM4;
  htim4.Init.Prescaler = 0;
  htim4.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim4.Init.Period = 65535;
  htim4.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim4.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  enc.EncoderMode = TIM_ENCODERMODE_TI12;
  enc.IC1Polarity = TIM_ICPOLARITY_RISING;
  enc.IC1Selection = TIM_ICSELECTION_DIRECTTI;
  enc.IC1Prescaler = TIM_ICPSC_DIV1;
  enc.IC1Filter = 4;
  enc.IC2Polarity = TIM_ICPOLARITY_RISING;
  enc.IC2Selection = TIM_ICSELECTION_DIRECTTI;
  enc.IC2Prescaler = TIM_ICPSC_DIV1;
  enc.IC2Filter = 4;
  if (HAL_TIM_Encoder_Init(&htim4, &enc) != HAL_OK) {
    Error_Handler();
  }

  master.MasterOutputTrigger = TIM_TRGO_RESET;
  master.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim4, &master) != HAL_OK) {
    Error_Handler();
  }
}

static void MX_TIM8_Init(void)
{
  TIM_Encoder_InitTypeDef enc = {0};
  TIM_MasterConfigTypeDef master = {0};

  /* TIM8 is on APB2, 216 MHz. Filter 4 is about 56 ns, still far
   * above a 500 kHz pulse train. PC6/PC7 use AF3 so TIM3 stays on
   * PB4/PB5. */
  htim8.Instance = TIM8;
  htim8.Init.Prescaler = 0;
  htim8.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim8.Init.Period = 65535;
  htim8.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim8.Init.RepetitionCounter = 0;
  htim8.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  enc.EncoderMode = TIM_ENCODERMODE_TI12;
  enc.IC1Polarity = TIM_ICPOLARITY_RISING;
  enc.IC1Selection = TIM_ICSELECTION_DIRECTTI;
  enc.IC1Prescaler = TIM_ICPSC_DIV1;
  enc.IC1Filter = 4;
  enc.IC2Polarity = TIM_ICPOLARITY_RISING;
  enc.IC2Selection = TIM_ICSELECTION_DIRECTTI;
  enc.IC2Prescaler = TIM_ICPSC_DIV1;
  enc.IC2Filter = 4;
  if (HAL_TIM_Encoder_Init(&htim8, &enc) != HAL_OK) {
    Error_Handler();
  }

  master.MasterOutputTrigger = TIM_TRGO_RESET;
  master.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim8, &master) != HAL_OK) {
    Error_Handler();
  }
}

static void MX_TIM14_Init(void)
{
  TIM_OC_InitTypeDef oc = {0};

  /* TIM14 is on APB1, 108 MHz. PF9 TIM14_CH1 AF9 is Reel 2 PUL-.
   * Same PWM shape as TIM1: not started at boot. */
  htim14.Instance = TIM14;
  htim14.Init.Prescaler = 0;
  htim14.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim14.Init.Period = 65535;
  htim14.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim14.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
  if (HAL_TIM_PWM_Init(&htim14) != HAL_OK) {
    Error_Handler();
  }

  oc.OCMode = TIM_OCMODE_PWM1;
  oc.Pulse = 0;
  oc.OCPolarity = TIM_OCPOLARITY_LOW;
  oc.OCFastMode = TIM_OCFAST_DISABLE;
  if (HAL_TIM_PWM_ConfigChannel(&htim14, &oc, TIM_CHANNEL_1) != HAL_OK) {
    Error_Handler();
  }
}

static void MX_TIM1_Init(void)
{
  TIM_OC_InitTypeDef oc = {0};
  TIM_BreakDeadTimeConfigTypeDef break_dt = {0};

  htim1.Instance = TIM1;
  htim1.Init.Prescaler = 0;
  htim1.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim1.Init.Period = 65535;
  htim1.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim1.Init.RepetitionCounter = 0;
  htim1.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
  if (HAL_TIM_PWM_Init(&htim1) != HAL_OK) {
    Error_Handler();
  }

  /* Placeholder until motor_hw programs the step rate. Not started. */
  oc.OCMode = TIM_OCMODE_PWM1;
  oc.Pulse = 0;
  oc.OCPolarity = TIM_OCPOLARITY_LOW;
  oc.OCFastMode = TIM_OCFAST_DISABLE;
  oc.OCIdleState = TIM_OCIDLESTATE_SET;
  oc.OCNPolarity = TIM_OCNPOLARITY_HIGH;
  oc.OCNIdleState = TIM_OCNIDLESTATE_RESET;
  if (HAL_TIM_PWM_ConfigChannel(&htim1, &oc, TIM_CHANNEL_1) != HAL_OK) {
    Error_Handler();
  }

  break_dt.OffStateRunMode = TIM_OSSR_DISABLE;
  break_dt.OffStateIDLEMode = TIM_OSSI_DISABLE;
  break_dt.LockLevel = TIM_LOCKLEVEL_OFF;
  break_dt.DeadTime = 0;
  break_dt.BreakState = TIM_BREAK_DISABLE;
  break_dt.BreakPolarity = TIM_BREAKPOLARITY_HIGH;
  break_dt.BreakFilter = 0;
  break_dt.Break2State = TIM_BREAK2_DISABLE;
  break_dt.Break2Polarity = TIM_BREAK2POLARITY_HIGH;
  break_dt.Break2Filter = 0;
  break_dt.AutomaticOutput = TIM_AUTOMATICOUTPUT_DISABLE;
  if (HAL_TIMEx_ConfigBreakDeadTime(&htim1, &break_dt) != HAL_OK) {
    Error_Handler();
  }
}

static void MX_USART3_UART_Init(void)
{
  huart3.Instance = USART3;
  huart3.Init.BaudRate = 115200;
  huart3.Init.WordLength = UART_WORDLENGTH_8B;
  huart3.Init.StopBits = UART_STOPBITS_1;
  huart3.Init.Parity = UART_PARITY_NONE;
  huart3.Init.Mode = UART_MODE_TX_RX;
  huart3.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart3.Init.OverSampling = UART_OVERSAMPLING_16;
  huart3.Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
  huart3.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;
  if (HAL_UART_Init(&huart3) != HAL_OK) {
    Error_Handler();
  }
}

static void MX_UART4_Init(void)
{
  /* Panel link: PC10 TX (CN8 pin 6), PC11 RX (CN8 pin 8), 115200 8N1.
   * Pins, clock and UART4_IRQn are in HAL_UART_MspInit. */
  huart4.Instance = UART4;
  huart4.Init.BaudRate = LINK_BAUD;
  huart4.Init.WordLength = UART_WORDLENGTH_8B;
  huart4.Init.StopBits = UART_STOPBITS_1;
  huart4.Init.Parity = UART_PARITY_NONE;
  huart4.Init.Mode = UART_MODE_TX_RX;
  huart4.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart4.Init.OverSampling = UART_OVERSAMPLING_16;
  huart4.Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
  huart4.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;
  if (HAL_UART_Init(&huart4) != HAL_OK) {
    Error_Handler();
  }
}

static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef gpio = {0};

  __HAL_RCC_GPIOB_CLK_ENABLE();
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOD_CLK_ENABLE();
  __HAL_RCC_GPIOE_CLK_ENABLE();
  __HAL_RCC_GPIOF_CLK_ENABLE();

  /* Release the step lines before the mode bits turn the driver on. */
  HAL_GPIO_WritePin(PUL_GPIO_Port, PUL_Pin, GPIO_PIN_SET);
  HAL_GPIO_WritePin(DIR_GPIO_Port, DIR_Pin, GPIO_PIN_SET);
  HAL_GPIO_WritePin(PUL2_GPIO_Port, PUL2_Pin, GPIO_PIN_SET);
  HAL_GPIO_WritePin(DIR2_GPIO_Port, DIR2_Pin, GPIO_PIN_SET);
  HAL_GPIO_WritePin(LD1_GPIO_Port, LD1_Pin, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(LD3_GPIO_Port, LD3_Pin, GPIO_PIN_RESET);

  gpio.Pin = PUL_Pin;
  gpio.Mode = GPIO_MODE_OUTPUT_OD;
  gpio.Pull = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
  HAL_GPIO_Init(PUL_GPIO_Port, &gpio);

  gpio.Pin = DIR_Pin;
  gpio.Mode = GPIO_MODE_OUTPUT_OD;
  gpio.Pull = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(DIR_GPIO_Port, &gpio);

  gpio.Pin = PUL2_Pin;
  gpio.Mode = GPIO_MODE_OUTPUT_OD;
  gpio.Pull = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
  HAL_GPIO_Init(PUL2_GPIO_Port, &gpio);

  gpio.Pin = DIR2_Pin;
  gpio.Mode = GPIO_MODE_OUTPUT_OD;
  gpio.Pull = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(DIR2_GPIO_Port, &gpio);

  gpio.Pin = ALM_Pin;
  gpio.Mode = GPIO_MODE_INPUT;
  gpio.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(ALM_GPIO_Port, &gpio);

  gpio.Pin = ALM2_Pin;
  gpio.Mode = GPIO_MODE_INPUT;
  gpio.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(ALM2_GPIO_Port, &gpio);

  /* B1 has an external pulldown on MB1137. Pressed = high. */
  gpio.Pin = B1_Pin;
  gpio.Mode = GPIO_MODE_INPUT;
  gpio.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(B1_GPIO_Port, &gpio);

  gpio.Pin = LD1_Pin | LD2_Pin | LD3_Pin;
  gpio.Mode = GPIO_MODE_OUTPUT_PP;
  gpio.Pull = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOB, &gpio);

  /* Encoder Z pins: rising edge, no pull. BML5 outputs are push-pull
   * 5 V and these pins are FT. PD11, PD14 and PB15 share EXTI15_10. */
  gpio.Pin = ENC1_Z_Pin;
  gpio.Mode = GPIO_MODE_IT_RISING;
  gpio.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(ENC1_Z_GPIO_Port, &gpio);

  gpio.Pin = ENC2_Z_Pin;
  gpio.Mode = GPIO_MODE_IT_RISING;
  gpio.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(ENC2_Z_GPIO_Port, &gpio);

  gpio.Pin = ENC3_Z_Pin;
  gpio.Mode = GPIO_MODE_IT_RISING;
  gpio.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(ENC3_Z_GPIO_Port, &gpio);

  /* Lower priority than TIM1 step (6), UART4 (6) and USART3 (7).
   * SysTick / HAL_GetTick stays at 15. */
  HAL_NVIC_SetPriority(EXTI15_10_IRQn, 8, 0);
  HAL_NVIC_EnableIRQ(EXTI15_10_IRQn);

  pins_ready = 1u;
}

void Error_Handler(void)
{
  __disable_irq();
  if (pins_ready) {
    (void)HAL_TIM_PWM_Stop(&htim1, TIM_CHANNEL_1);
    (void)HAL_TIM_PWM_Stop(&htim14, TIM_CHANNEL_1);
    HAL_GPIO_WritePin(PUL_GPIO_Port, PUL_Pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(DIR_GPIO_Port, DIR_Pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(PUL2_GPIO_Port, PUL2_Pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(DIR2_GPIO_Port, DIR2_Pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(LD3_GPIO_Port, LD3_Pin, GPIO_PIN_SET);
  }
  while (1) {
  }
}
