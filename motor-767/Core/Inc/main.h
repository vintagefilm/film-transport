/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.h
  * @brief          : Header for main.c. Pin names for the panel-link motor.
  ******************************************************************************
  */
/* USER CODE END Header */

#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32f7xx_hal.h"

void Error_Handler(void);

/* NUCLEO-F767ZI (MB1137) and the Zio rev A2 J1 MOTION header.
 * PE9, PF13 and PF14 are 5 V tolerant (DS11532 Table 11). */
#define PUL_Pin           GPIO_PIN_9   /* TIM1_CH1, CN10-4,  Zio J1-13, PUL- */
#define PUL_GPIO_Port     GPIOE
#define DIR_Pin           GPIO_PIN_13  /* CN10-2, Zio J1-15, DIR- */
#define DIR_GPIO_Port     GPIOF
#define ALM_Pin           GPIO_PIN_14  /* CN10-8, Zio J1-18, ALM+ */
#define ALM_GPIO_Port     GPIOF
#define B1_Pin            GPIO_PIN_13  /* blue user button, active high */
#define B1_GPIO_Port      GPIOC
#define LD1_Pin           GPIO_PIN_0   /* green: fast blink = link, slow = waiting */
#define LD1_GPIO_Port     GPIOB
#define LD2_Pin           GPIO_PIN_7   /* blue, on while the motor is stepping */
#define LD2_GPIO_Port     GPIOB
#define LD3_Pin           GPIO_PIN_14  /* red, latched ALM */
#define LD3_GPIO_Port     GPIOB
#define LINK_TX_Pin       GPIO_PIN_10  /* UART4_TX, CN8 pin 6, to panel RX */
#define LINK_TX_GPIO_Port GPIOC
#define LINK_RX_Pin       GPIO_PIN_11  /* UART4_RX, CN8 pin 8, from panel TX */
#define LINK_RX_GPIO_Port GPIOC
/* Gate Counter Encoder, CALT GHS38-06G2500BML5. PB4/PB5/PD14 are FT.
 * PA6/PA7 stay unused so JP6 can remain ON for Ethernet RMII. */
#define ENC1_A_Pin        GPIO_PIN_4   /* TIM3_CH1 AF2, CN7-19, A green */
#define ENC1_A_GPIO_Port  GPIOB
#define ENC1_B_Pin        GPIO_PIN_5   /* TIM3_CH2 AF2, CN7-13, B white */
#define ENC1_B_GPIO_Port  GPIOB
#define ENC1_Z_Pin        GPIO_PIN_14  /* EXTI14 rising, CN7-16, Z yellow */
#define ENC1_Z_GPIO_Port  GPIOD

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
