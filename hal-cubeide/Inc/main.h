#ifndef __MAIN_H
#define __MAIN_H

#include "stm32u5xx_hal.h"

/* NUCLEO-U575ZI-Q user LED LD1 (green) is on PC7 */
#define LD1_GPIO_PORT GPIOC
#define LD1_PIN       GPIO_PIN_7

void Error_Handler(void);

#endif /* __MAIN_H */
