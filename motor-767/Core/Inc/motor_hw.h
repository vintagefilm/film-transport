/* HAL side of the panel-driven motor. motion/ decides; this file touches pins. */
#ifndef MOTOR_HW_H
#define MOTOR_HW_H

#include "panel_motor.h"
#include "stm32f7xx_hal.h"

void motor_hw_init(void);
void motor_hw_apply(const panel_motor_t *motor);
void motor_hw_heartbeat(uint32_t now_ms, uint8_t link_alive);
void motor_hw_log(const panel_motor_t *motor, uint32_t now_ms, uint32_t rx_drop, uint32_t rx_err);
void motor_hw_emergency_stop(void);
void motor_hw_assert_failed(void);
void motor_hw_watchdog_init(void);
void motor_hw_watchdog_refresh(void);
uint8_t motor_hw_button_down(void);
uint8_t motor_hw_alarm_high(void);
uint8_t motor_hw_alarm1_high(void);
uint8_t motor_hw_alarm2_high(void);
int32_t motor_hw_pulse_pos(void);
uint32_t motor_hw_step_pulses(void);
uint8_t motor_hw_step_done(void);
void motor_hw_tim_period_elapsed(TIM_HandleTypeDef *htim);

#endif /* MOTOR_HW_H */
