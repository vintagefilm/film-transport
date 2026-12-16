#ifndef __MAIN_H
#define __MAIN_H

#include "stm32u5xx_hal.h"

/* NUCLEO-U575ZI-Q user LEDs (from ST's BSP, stm32u5xx_nucleo.h) */
#define LD1_GPIO_PORT GPIOC   /* green */
#define LD1_PIN       GPIO_PIN_7
#define LD2_GPIO_PORT GPIOB   /* blue */
#define LD2_PIN       GPIO_PIN_7
#define LD3_GPIO_PORT GPIOG   /* red, port G needs VDDIO2 */
#define LD3_PIN       GPIO_PIN_2

void Error_Handler(void);

#endif /* __MAIN_H */
