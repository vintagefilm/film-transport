/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    stm32f7xx_it.c
  * @brief   Interrupt handlers
  ******************************************************************************
  */
/* USER CODE END Header */

#include "main.h"
#include "lamp_hw.h"
#include "motor_hw.h"
#include "stm32f7xx_it.h"

extern TIM_HandleTypeDef htim1;
extern TIM_HandleTypeDef htim13;
extern TIM_HandleTypeDef htim14;
extern TIM_HandleTypeDef htim6;
extern UART_HandleTypeDef huart3;
extern UART_HandleTypeDef huart4;

void NMI_Handler(void)
{
  lamp_hw_cut();
  motor_hw_emergency_stop();
  while (1) {
  }
}

void HardFault_Handler(void)
{
  lamp_hw_cut();
  motor_hw_emergency_stop();
  while (1) {
  }
}

void MemManage_Handler(void)
{
  lamp_hw_cut();
  motor_hw_emergency_stop();
  while (1) {
  }
}

void BusFault_Handler(void)
{
  lamp_hw_cut();
  motor_hw_emergency_stop();
  while (1) {
  }
}

void UsageFault_Handler(void)
{
  lamp_hw_cut();
  motor_hw_emergency_stop();
  while (1) {
  }
}

/* SysTick_Handler is xPortSysTickHandler in FreeRTOSConfig.h. */

/* USER CODE BEGIN 1 */
void USART3_IRQHandler(void)
{
  HAL_UART_IRQHandler(&huart3);
}

void UART4_IRQHandler(void)
{
  HAL_UART_IRQHandler(&huart4);
}

void TIM1_UP_TIM10_IRQHandler(void)
{
  HAL_TIM_IRQHandler(&htim1);
}

void TIM8_UP_TIM13_IRQHandler(void)
{
  /* TIM13 shares this vector with TIM8 update.
   * TIM8 is an encoder and does not enable the update interrupt. */
  HAL_TIM_IRQHandler(&htim13);
}

void TIM8_TRG_COM_TIM14_IRQHandler(void)
{
  /* TIM14 shares this vector with TIM8 trigger/commutation.
   * TIM8 is an encoder and does not enable those interrupts. */
  HAL_TIM_IRQHandler(&htim14);
}

void TIM6_DAC_IRQHandler(void)
{
  HAL_TIM_IRQHandler(&htim6);
}

void EXTI15_10_IRQHandler(void)
{
  /* PD11 EXTI11, PD14 EXTI14 and PB15 EXTI15 share this vector.
   * Each HAL call checks and clears only its own pending bit. */
  HAL_GPIO_EXTI_IRQHandler(ENC2_Z_Pin);
  HAL_GPIO_EXTI_IRQHandler(ENC1_Z_Pin);
  HAL_GPIO_EXTI_IRQHandler(ENC3_Z_Pin);
}
/* USER CODE END 1 */
