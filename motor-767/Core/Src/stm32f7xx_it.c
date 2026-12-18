/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    stm32f7xx_it.c
  * @brief   Interrupt handlers
  ******************************************************************************
  */
/* USER CODE END Header */

#include "main.h"
#include "stm32f7xx_it.h"

extern TIM_HandleTypeDef htim1;
extern UART_HandleTypeDef huart4;

void NMI_Handler(void)
{
  while (1) {
  }
}

void HardFault_Handler(void)
{
  while (1) {
  }
}

void MemManage_Handler(void)
{
  while (1) {
  }
}

void BusFault_Handler(void)
{
  while (1) {
  }
}

void UsageFault_Handler(void)
{
  while (1) {
  }
}

void SysTick_Handler(void)
{
  HAL_IncTick();
}

/* USER CODE BEGIN 1 */
void UART4_IRQHandler(void)
{
  HAL_UART_IRQHandler(&huart4);
}
/* USER CODE END 1 */
