/* HAL side of the motor blinky. motion/ decides; this file touches pins. */
#ifndef MOTOR_HW_H
#define MOTOR_HW_H

#include "motor_cycle.h"

void motor_hw_init(const motor_cycle_t *cycle);
void motor_hw_apply(const motor_cycle_t *cycle);
void motor_hw_heartbeat(uint32_t now_ms);
void motor_hw_log(const motor_cycle_t *cycle, uint32_t now_ms);
uint8_t motor_hw_button_down(void);
uint8_t motor_hw_alarm_high(void);

#endif /* MOTOR_HW_H */
