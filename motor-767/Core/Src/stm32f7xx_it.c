/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    stm32f7xx_it.c
  * @brief   Interrupt handlers
  ******************************************************************************
  */
/* USER CODE END Header */

#include "main.h"
#include "motor_hw.h"
#include "stm32f7xx_it.h"

extern TIM_HandleTypeDef htim1;
extern UART_HandleTypeDef huart3;
extern UART_HandleTypeDef huart4;

void NMI_Handler(void)
{
  motor_hw_emergency_stop();
  while (1) {
  }
}

void HardFault_Handler(void)
{
  motor_hw_emergency_stop();
  while (1) {
  }
}

void MemManage_Handler(void)
{
  motor_hw_emergency_stop();
  while (1) {
  }
}

void BusFault_Handler(void)
{
  motor_hw_emergency_stop();
  while (1) {
  }
}

void UsageFault_Handler(void)
{
  motor_hw_emergency_stop();
  while (1) {
  }
}

void SysTick_Handler(void)
{
  HAL_IncTick();
}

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

void EXTI15_10_IRQHandler(void)
{
  HAL_GPIO_EXTI_IRQHandler(ENC1_Z_Pin);
}
/* USER CODE END 1 */
