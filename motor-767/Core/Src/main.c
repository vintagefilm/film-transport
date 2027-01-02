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
#include "cmsis_os.h"

#include "app_freertos.h"
#include "can_bench.h"
#include "console.h"
#include "encoder_quad.h"
#include "lamp_hw.h"
#include "motor_hw.h"
#include "panel_link.h"
#include "panel_motor.h"

TIM_HandleTypeDef htim1;
TIM_HandleTypeDef htim3;
TIM_HandleTypeDef htim4;
TIM_HandleTypeDef htim8;
TIM_HandleTypeDef htim13;
TIM_HandleTypeDef htim14;
UART_HandleTypeDef huart3;
UART_HandleTypeDef huart4;
CAN_HandleTypeDef hcan1;

static uint8_t pins_ready;

static void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_TIM3_Init(void);
static void MX_TIM4_Init(void);
static void MX_TIM8_Init(void);
static void MX_TIM1_Init(void);
static void MX_TIM13_Init(void);
static void MX_TIM14_Init(void);
static void MX_USART3_UART_Init(void);
static void MX_UART4_Init(void);
static void MX_CAN1_Init(void);

/* Definitions for MotionTask */
osThreadId_t MotionTaskHandle;
const osThreadAttr_t MotionTask_attributes = {
  .name = "MotionTask",
  .stack_size = 512 * 4,
  .priority = (osPriority_t) osPriorityRealtime,
};
/* Definitions for CameraTriggerTask */
osThreadId_t CameraTriggerTaskHandle;
const osThreadAttr_t CameraTriggerTask_attributes = {
  .name = "CameraTriggerTask",
  .stack_size = 256 * 4,
  .priority = (osPriority_t) osPriorityHigh,
};
/* Definitions for TensionTask */
osThreadId_t TensionTaskHandle;
const osThreadAttr_t TensionTask_attributes = {
  .name = "TensionTask",
  .stack_size = 256 * 4,
  .priority = (osPriority_t) osPriorityAboveNormal,
};
/* Definitions for ConsoleTask */
osThreadId_t ConsoleTaskHandle;
const osThreadAttr_t ConsoleTask_attributes = {
  .name = "ConsoleTask",
  .stack_size = 1024 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for defaultTask */
osThreadId_t defaultTaskHandle;
const osThreadAttr_t defaultTask_attributes = {
  .name = "defaultTask",
  .stack_size = 256 * 4,
  .priority = (osPriority_t) osPriorityLow,
};

int main(void)
{
  SCB_EnableICache();
  SCB_EnableDCache();

  HAL_Init();
  /* Drive the lamp pins low before the rest of GPIO init. Reset leaves
   * PE9/PE11/PE13/PE14 analog; the driver 10 kOhm pulldown holds the
   * EG27324 input low until this runs. */
  lamp_hw_boot_safe();
  SystemClock_Config();

  MX_GPIO_Init();
  MX_USART3_UART_Init();
  MX_UART4_Init();
  MX_TIM3_Init();
  MX_TIM4_Init();
  MX_TIM8_Init();
  MX_TIM1_Init();
  MX_TIM13_Init();
  MX_TIM14_Init();
  MX_CAN1_Init();
  __HAL_DBGMCU_FREEZE_TIM3();
  __HAL_DBGMCU_FREEZE_TIM4();
  __HAL_DBGMCU_FREEZE_TIM8();
  __HAL_DBGMCU_FREEZE_TIM1();
  __HAL_DBGMCU_FREEZE_TIM13();
  __HAL_DBGMCU_FREEZE_TIM14();
  __HAL_DBGMCU_FREEZE_IWDG();

  /* USER CODE BEGIN 2 */
  app_freertos_init();
  /* USER CODE END 2 */

  osKernelInitialize();

  MotionTaskHandle = osThreadNew(StartMotionTask, NULL, &MotionTask_attributes);
  CameraTriggerTaskHandle = osThreadNew(StartCameraTriggerTask, NULL,
                                        &CameraTriggerTask_attributes);
  TensionTaskHandle = osThreadNew(StartTensionTask, NULL, &TensionTask_attributes);
  ConsoleTaskHandle = osThreadNew(StartConsoleTask, NULL, &ConsoleTask_attributes);
  defaultTaskHandle = osThreadNew(StartDefaultTask, NULL, &defaultTask_attributes);

  osKernelStart();

  while (1) {
  }
}

void SystemClock_Config(void)
{
  RCC_OscInitTypeDef osc = {0};
  RCC_ClkInitTypeDef clk = {0};

  /* 216 MHz from the 8 MHz ST-LINK MCO (HSE bypass). Overdrive is
   * required above 180 MHz. APB1 /4 makes TIM13 and TIM14 108 MHz. */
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

static void MX_TIM1_Init(void)
{
  TIM_OC_InitTypeDef oc = {0};
  TIM_BreakDeadTimeConfigTypeDef bdtr = {0};
  TIM_MasterConfigTypeDef master = {0};

  /* TIM1 is on APB2, 216 MHz. PSC 215 gives a 1 MHz tick.
   * ARR 1999 is 500 Hz. CCR 20 is a 20 us active-high pulse.
   * Channels stay off until `lamp test`. Break is unused: PE15 is
   * not configured. Pins stay GPIO low until a test starts. */
  htim1.Instance = TIM1;
  htim1.Init.Prescaler = 215;
  htim1.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim1.Init.Period = 1999;
  htim1.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim1.Init.RepetitionCounter = 0;
  htim1.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
  if (HAL_TIM_PWM_Init(&htim1) != HAL_OK) {
    Error_Handler();
  }

  oc.OCMode = TIM_OCMODE_PWM1;
  oc.Pulse = 0;
  oc.OCPolarity = TIM_OCPOLARITY_HIGH;
  oc.OCNPolarity = TIM_OCNPOLARITY_HIGH;
  oc.OCFastMode = TIM_OCFAST_DISABLE;
  oc.OCIdleState = TIM_OCIDLESTATE_RESET;
  oc.OCNIdleState = TIM_OCNIDLESTATE_RESET;
  if (HAL_TIM_PWM_ConfigChannel(&htim1, &oc, TIM_CHANNEL_1) != HAL_OK ||
      HAL_TIM_PWM_ConfigChannel(&htim1, &oc, TIM_CHANNEL_2) != HAL_OK ||
      HAL_TIM_PWM_ConfigChannel(&htim1, &oc, TIM_CHANNEL_3) != HAL_OK ||
      HAL_TIM_PWM_ConfigChannel(&htim1, &oc, TIM_CHANNEL_4) != HAL_OK) {
    Error_Handler();
  }

  master.MasterOutputTrigger = TIM_TRGO_RESET;
  master.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim1, &master) != HAL_OK) {
    Error_Handler();
  }

  bdtr.OffStateRunMode = TIM_OSSR_DISABLE;
  bdtr.OffStateIDLEMode = TIM_OSSI_DISABLE;
  bdtr.LockLevel = TIM_LOCKLEVEL_OFF;
  bdtr.DeadTime = 0;
  bdtr.BreakState = TIM_BREAK_DISABLE;
  bdtr.BreakPolarity = TIM_BREAKPOLARITY_HIGH;
  bdtr.AutomaticOutput = TIM_AUTOMATICOUTPUT_DISABLE;
  if (HAL_TIMEx_ConfigBreakDeadTime(&htim1, &bdtr) != HAL_OK) {
    Error_Handler();
  }
}

static void MX_TIM13_Init(void)
{
  TIM_OC_InitTypeDef oc = {0};

  /* TIM13 is on APB1, 108 MHz. PF8 TIM13_CH1 AF9 is Reel 1 PUL-.
   * Same PWM shape as TIM14: not started at boot. TIM13 has no
   * repetition counter, break, or MOE. */
  htim13.Instance = TIM13;
  htim13.Init.Prescaler = 0;
  htim13.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim13.Init.Period = 65535;
  htim13.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim13.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
  if (HAL_TIM_PWM_Init(&htim13) != HAL_OK) {
    Error_Handler();
  }

  oc.OCMode = TIM_OCMODE_PWM1;
  oc.Pulse = 0;
  oc.OCPolarity = TIM_OCPOLARITY_LOW;
  oc.OCFastMode = TIM_OCFAST_DISABLE;
  if (HAL_TIM_PWM_ConfigChannel(&htim13, &oc, TIM_CHANNEL_1) != HAL_OK) {
    Error_Handler();
  }
}

static void MX_TIM14_Init(void)
{
  TIM_OC_InitTypeDef oc = {0};

  /* TIM14 is on APB1, 108 MHz. PF9 TIM14_CH1 AF9 is Reel 2 PUL-.
   * Same PWM shape as TIM13: not started at boot. */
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

static void MX_CAN1_Init(void)
{
  /* CAN1 is on APB1. SystemClock_Config sets PCLK1 = 54 MHz
   * (HCLK 216 MHz, APB1 /4). 1 Mbit/s with 0% error:
   *   Prescaler 3, 18 tq/bit, BS1 14, BS2 3, SJW 1
   *   bitrate = 54e6 / (3 * (1+14+3)) = 1 000 000
   *   sample point = (1+14)/18 = 83.33%
   * Normal mode. Filter, start, and the no-TX-on-boot rule are in
   * can_bench_init(). */
  hcan1.Instance = CAN1;
  hcan1.Init.Prescaler = 3;
  hcan1.Init.Mode = CAN_MODE_NORMAL;
  hcan1.Init.SyncJumpWidth = CAN_SJW_1TQ;
  hcan1.Init.TimeSeg1 = CAN_BS1_14TQ;
  hcan1.Init.TimeSeg2 = CAN_BS2_3TQ;
  hcan1.Init.TimeTriggeredMode = DISABLE;
  hcan1.Init.AutoBusOff = ENABLE;
  hcan1.Init.AutoWakeUp = DISABLE;
  hcan1.Init.AutoRetransmission = DISABLE;
  hcan1.Init.ReceiveFifoLocked = DISABLE;
  hcan1.Init.TransmitFifoPriority = DISABLE;
  if (HAL_CAN_Init(&hcan1) != HAL_OK) {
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

  /* Lamp outputs stay push-pull low. TIM1 AF is applied only for a test. */
  lamp_hw_boot_safe();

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

  /* ENC1 Z: rising edge, no internal pull. The Gate Counter Encoder is
   * CALT GHS38-06G2500BML5. CALT code L5 is a 5 V line driver, and the
   * A-/B-/Z- leads stay heat-shrunk. Joanne's Dec 27 adapter board adds
   * a 10 kOhm pull-up on Z. Why the pull-up was required is not
   * confirmed. These pins are FT. PD14 shares EXTI15_10.
   * ENC2 Z (PD11) and ENC3 Z (PB15) are unwired: pulldown holds them
   * low so a floating input cannot raise a false index interrupt. */
  gpio.Pin = ENC1_Z_Pin;
  gpio.Mode = GPIO_MODE_IT_RISING;
  gpio.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(ENC1_Z_GPIO_Port, &gpio);

  gpio.Pin = ENC2_Z_Pin;
  gpio.Mode = GPIO_MODE_IT_RISING;
  gpio.Pull = GPIO_PULLDOWN;
  HAL_GPIO_Init(ENC2_Z_GPIO_Port, &gpio);

  gpio.Pin = ENC3_Z_Pin;
  gpio.Mode = GPIO_MODE_IT_RISING;
  gpio.Pull = GPIO_PULLDOWN;
  HAL_GPIO_Init(ENC3_Z_GPIO_Port, &gpio);

  /* Lower priority than TIM13/TIM14 step (6), UART4 (6) and USART3 (7).
   * SysTick / HAL_GetTick stays at 15. */
  HAL_NVIC_SetPriority(EXTI15_10_IRQn, 8, 0);
  HAL_NVIC_EnableIRQ(EXTI15_10_IRQn);

  pins_ready = 1u;
}

void Error_Handler(void)
{
  __disable_irq();
  if (pins_ready) {
    (void)HAL_TIM_PWM_Stop(&htim13, TIM_CHANNEL_1);
    (void)HAL_TIM_PWM_Stop(&htim14, TIM_CHANNEL_1);
    HAL_GPIO_WritePin(PUL_GPIO_Port, PUL_Pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(DIR_GPIO_Port, DIR_Pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(PUL2_GPIO_Port, PUL2_Pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(DIR2_GPIO_Port, DIR2_Pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(LD3_GPIO_Port, LD3_Pin, GPIO_PIN_SET);
  }
  lamp_hw_cut();
  while (1) {
  }
}
