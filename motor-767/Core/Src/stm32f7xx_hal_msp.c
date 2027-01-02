/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    stm32f7xx_hal_msp.c
  * @brief   Peripheral clocks and pin setup called from HAL_*_Init.
  ******************************************************************************
  */
/* USER CODE END Header */

#include "main.h"

void HAL_MspInit(void)
{
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_RCC_SYSCFG_CLK_ENABLE();
}

void HAL_TIM_PWM_MspInit(TIM_HandleTypeDef *htim)
{
  if (htim->Instance == TIM1) {
    /* PE9/PE11/PE13/PE14 stay GPIO push-pull low until lamp_hw starts
     * the selected channel. Configuring the AF here would let a TIM1
     * idle glitch reach the EG27324 input. */
    __HAL_RCC_TIM1_CLK_ENABLE();
    HAL_NVIC_SetPriority(TIM1_UP_TIM10_IRQn, 6, 0);
    HAL_NVIC_EnableIRQ(TIM1_UP_TIM10_IRQn);
    return;
  }
  if (htim->Instance == TIM13) {
    /* PF8 stays a released open-drain GPIO until motor_hw starts the
     * pulse train. Configuring the AF here would let the timer's idle
     * level (reset = low) sink the opto during bring-up. */
    __HAL_RCC_TIM13_CLK_ENABLE();
    return;
  }
  if (htim->Instance == TIM14) {
    /* PF9 stays a released open-drain GPIO until Reel 2 starts. */
    __HAL_RCC_TIM14_CLK_ENABLE();
  }
}

void HAL_TIM_Encoder_MspInit(TIM_HandleTypeDef *htim)
{
  GPIO_InitTypeDef gpio = {0};

  gpio.Mode = GPIO_MODE_AF_PP;
  gpio.Pull = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH;

  if (htim->Instance == TIM3) {
    __HAL_RCC_TIM3_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();

    /* Gate Counter Encoder A/B: PB4 TIM3_CH1, PB5 TIM3_CH2, AF2.
     * CN7-19 and CN7-13. CALT L5 is a 5 V line driver; A-/B- stay
     * heat-shrunk. Pins are FT. No internal pull: the adapter board
     * has the 10 kOhm pull-ups. Why those pull-ups were required is
     * not confirmed. PA6/PA7 are not used. */
    gpio.Pin = ENC1_A_Pin | ENC1_B_Pin;
    gpio.Alternate = GPIO_AF2_TIM3;
    HAL_GPIO_Init(GPIOB, &gpio);
    return;
  }

  if (htim->Instance == TIM4) {
    __HAL_RCC_TIM4_CLK_ENABLE();
    __HAL_RCC_GPIOD_CLK_ENABLE();

    /* Dancer 1 A/B: PD12 TIM4_CH1, PD13 TIM4_CH2, AF2.
     * CN10-21 and CN10-19. ENC2 is removed: internal pulldown so the
     * unwired inputs do not float and invent counts. */
    gpio.Pull = GPIO_PULLDOWN;
    gpio.Pin = ENC2_A_Pin | ENC2_B_Pin;
    gpio.Alternate = GPIO_AF2_TIM4;
    HAL_GPIO_Init(GPIOD, &gpio);
    gpio.Pull = GPIO_NOPULL;
    return;
  }

  if (htim->Instance == TIM8) {
    __HAL_RCC_TIM8_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();

    /* Dancer 2 A/B: PC6 TIM8_CH1, PC7 TIM8_CH2, AF3.
     * CN7-1 and CN7-11. AF3 keeps TIM3 on PB4/PB5. ENC3 is removed:
     * internal pulldown so the unwired inputs do not float. */
    gpio.Pull = GPIO_PULLDOWN;
    gpio.Pin = ENC3_A_Pin | ENC3_B_Pin;
    gpio.Alternate = GPIO_AF3_TIM8;
    HAL_GPIO_Init(GPIOC, &gpio);
  }
}

void HAL_UART_MspInit(UART_HandleTypeDef *huart)
{
  GPIO_InitTypeDef gpio = {0};

  if (huart->Instance == USART3) {
    __HAL_RCC_USART3_CLK_ENABLE();
    __HAL_RCC_GPIOD_CLK_ENABLE();

    /* ST-LINK virtual COM port: PD8 TX, PD9 RX, AF7. */
    gpio.Pin = GPIO_PIN_8 | GPIO_PIN_9;
    gpio.Mode = GPIO_MODE_AF_PP;
    gpio.Pull = GPIO_PULLUP;
    gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    gpio.Alternate = GPIO_AF7_USART3;
    HAL_GPIO_Init(GPIOD, &gpio);

    HAL_NVIC_SetPriority(USART3_IRQn, 7, 0);
    HAL_NVIC_EnableIRQ(USART3_IRQn);
    return;
  }

  if (huart->Instance == UART4) {
    __HAL_RCC_UART4_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();

    /* Panel link, AF8, no flow control. PC10 TX = CN8 pin 6,
     * PC11 RX = CN8 pin 8. Cross these to the panel. */
    gpio.Pin = GPIO_PIN_10 | GPIO_PIN_11;
    gpio.Mode = GPIO_MODE_AF_PP;
    gpio.Pull = GPIO_PULLUP;
    gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    gpio.Alternate = GPIO_AF8_UART4;
    HAL_GPIO_Init(GPIOC, &gpio);

    HAL_NVIC_SetPriority(UART4_IRQn, 6, 0);
    HAL_NVIC_EnableIRQ(UART4_IRQn);
  }
}

void HAL_CAN_MspInit(CAN_HandleTypeDef *hcan)
{
  GPIO_InitTypeDef gpio = {0};

  if (hcan->Instance != CAN1) {
    return;
  }

  __HAL_RCC_CAN1_CLK_ENABLE();
  __HAL_RCC_GPIOD_CLK_ENABLE();

  /* CAN1: PD0 RX CN9-25, PD1 TX CN9-27, AF9. Do not touch PD8/PD9
   * USART3 or PD11/PD12/PD13/PD14 encoder pins on the same port.
   * PD0 pull-up keeps RX recessive if the transceiver is unplugged. */
  gpio.Mode = GPIO_MODE_AF_PP;
  gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
  gpio.Alternate = GPIO_AF9_CAN1;
  gpio.Pin = CAN1_RX_Pin;
  gpio.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(GPIOD, &gpio);
  gpio.Pin = CAN1_TX_Pin;
  gpio.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOD, &gpio);
}

void HAL_CAN_MspDeInit(CAN_HandleTypeDef *hcan)
{
  if (hcan->Instance != CAN1) {
    return;
  }
  __HAL_RCC_CAN1_CLK_DISABLE();
  HAL_GPIO_DeInit(GPIOD, CAN1_RX_Pin | CAN1_TX_Pin);
}

void HAL_UART_MspDeInit(UART_HandleTypeDef *huart)
{
  if (huart->Instance == USART3) {
    HAL_NVIC_DisableIRQ(USART3_IRQn);
    __HAL_RCC_USART3_CLK_DISABLE();
    HAL_GPIO_DeInit(GPIOD, GPIO_PIN_8 | GPIO_PIN_9);
    return;
  }
  if (huart->Instance == UART4) {
    HAL_NVIC_DisableIRQ(UART4_IRQn);
    __HAL_RCC_UART4_CLK_DISABLE();
    HAL_GPIO_DeInit(GPIOC, GPIO_PIN_10 | GPIO_PIN_11);
  }
}
