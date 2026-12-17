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
/* The bench cycle is not stepped from this interrupt. main() drains
 * HAL_GetTick() so the UART log and the PWM update stay out of the IRQ. */
/* USER CODE END 1 */
