/* TIM1 lamp-test outputs for lamp-driver-revB1. HAL only. */
#ifndef LAMP_HW_H
#define LAMP_HW_H

#include <stdint.h>

#include "stm32f7xx_hal.h"

void lamp_hw_boot_safe(void);
void lamp_hw_init(void);
void lamp_hw_bind_busy(uint8_t (*motors_busy)(void), uint8_t (*alarm)(void));
int lamp_hw_start(uint8_t channel);
void lamp_hw_stop(void);
void lamp_hw_cut(void);
void lamp_hw_poll(void);
uint8_t lamp_hw_active(void);
void lamp_hw_tim_period_elapsed(TIM_HandleTypeDef *htim);
void lamp_hw_print_report(void);

#endif /* LAMP_HW_H */
