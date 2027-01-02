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

/* NUCLEO-F767ZI (MB1137). Reel 1 Motor PUL- moved to PF8 TIM13_CH1
 * so TIM1 is free for the lamp-driver-revB1 strobe. PF8, PF13 and
 * PF14 are 5 V tolerant (DS11532 Table 11). */
#define LAMP1_Pin         GPIO_PIN_9   /* TIM1_CH1 AF1, CN10-4, LAMP1 */
#define LAMP1_GPIO_Port   GPIOE
#define LAMP2_Pin         GPIO_PIN_11  /* TIM1_CH2 AF1, CN10-6, LAMP2 */
#define LAMP2_GPIO_Port   GPIOE
#define LAMP3_Pin         GPIO_PIN_13  /* TIM1_CH3 AF1, CN10-10, LAMP3 */
#define LAMP3_GPIO_Port   GPIOE
#define LAMP4_Pin         GPIO_PIN_14  /* TIM1_CH4 AF1, CN10-28, LAMP4 */
#define LAMP4_GPIO_Port   GPIOE
#define PUL_Pin           GPIO_PIN_8   /* TIM13_CH1 AF9, CN9-24, Reel 1 PUL- */
#define PUL_GPIO_Port     GPIOF
#define DIR_Pin           GPIO_PIN_13  /* CN10-2, Zio J1-15, DIR- */
#define DIR_GPIO_Port     GPIOF
#define ALM_Pin           GPIO_PIN_14  /* CN10-8, Zio J1-18, Reel 1 alarm */
#define ALM_GPIO_Port     GPIOF
/* Reel 2 Motor, take-up, right. UM1974 Table 19. PF9 is TIM14_CH1 AF9. */
#define PUL2_Pin          GPIO_PIN_9   /* TIM14_CH1, CN9-28, Reel 2 PUL- */
#define PUL2_GPIO_Port    GPIOF
#define DIR2_Pin          GPIO_PIN_3   /* CN9-22, Reel 2 DIR- */
#define DIR2_GPIO_Port    GPIOE
#define ALM2_Pin          GPIO_PIN_4   /* CN9-16, Reel 2 ALM+, pull-up, high = alarm */
#define ALM2_GPIO_Port    GPIOE
#define B1_Pin            GPIO_PIN_13  /* blue user button, active high */
#define B1_GPIO_Port      GPIOC
#define LD1_Pin           GPIO_PIN_0   /* green: fast blink = link, slow = waiting */
#define LD1_GPIO_Port     GPIOB
#define LD2_Pin           GPIO_PIN_7   /* blue, Reel 2 alarm latched */
#define LD2_GPIO_Port     GPIOB
#define LD3_Pin           GPIO_PIN_14  /* red, Reel 1 alarm latched */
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
/* Dancer 1 encoder. PD12/PD13/PD11 are FT. ENC2 is removed; firmware
 * pulldowns these pins while they are unwired. */
#define ENC2_A_Pin        GPIO_PIN_12  /* TIM4_CH1 AF2, CN10-21 */
#define ENC2_A_GPIO_Port  GPIOD
#define ENC2_B_Pin        GPIO_PIN_13  /* TIM4_CH2 AF2, CN10-19 */
#define ENC2_B_GPIO_Port  GPIOD
#define ENC2_Z_Pin        GPIO_PIN_11  /* EXTI11 rising, CN10-23 */
#define ENC2_Z_GPIO_Port  GPIOD
/* Dancer 2 encoder. PC6/PC7 use TIM8 AF3 so TIM3 stays on PB4/PB5.
 * PB15 is EXTI15; leave TIM8_CH3N off. ENC3 is removed; firmware
 * pulldowns these pins while they are unwired. */
#define ENC3_A_Pin        GPIO_PIN_6   /* TIM8_CH1 AF3, CN7-1 */
#define ENC3_A_GPIO_Port  GPIOC
#define ENC3_B_Pin        GPIO_PIN_7   /* TIM8_CH2 AF3, CN7-11 */
#define ENC3_B_GPIO_Port  GPIOC
#define ENC3_Z_Pin        GPIO_PIN_15  /* EXTI15 rising, CN7-3 */
#define ENC3_Z_GPIO_Port  GPIOB
/* Take-up tension motor CAN1. PD0/PD1 are FT. SN65HVD230 on 3.3 V. */
#define CAN1_RX_Pin       GPIO_PIN_0   /* CAN1_RX AF9, CN9-25 */
#define CAN1_RX_GPIO_Port GPIOD
#define CAN1_TX_Pin       GPIO_PIN_1   /* CAN1_TX AF9, CN9-27 */
#define CAN1_TX_GPIO_Port GPIOD

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
