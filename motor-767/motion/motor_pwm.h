/* Step-pulse timing for a 16-bit timer (TIM13 / TIM14 on the F767).
 *
 * Pure arithmetic: the HAL layer programs PSC, ARR and CCR from this
 * and does not invent its own divider. Duty is as close to 50% as the
 * integer period allows, and the active half is rejected if it would
 * be shorter than min_pulse_us.
 */
#ifndef MOTOR_PWM_H
#define MOTOR_PWM_H

#include <stdint.h>

#define MOTOR_MIN_PULSE_US  10u
#define MOTOR_TIMCLK_HZ     108000000u  /* APB1 timer clock at 216 MHz SYSCLK */
#define MOTOR_TIM1CLK_HZ    216000000u  /* former Reel 1 TIM1 APB2 clock */

typedef struct {
  uint16_t psc;            /* TIMx_PSC, divides timclk by psc + 1 */
  uint16_t arr;            /* TIMx_ARR */
  uint16_t ccr;            /* TIMx_CCR, active ticks at the prescaled clock */
  uint32_t period_ticks;   /* (psc + 1) * (arr + 1), in timclk ticks */
  uint32_t pulse_ticks;    /* ccr * (psc + 1), active level */
} motor_pwm_timing_t;

/* 0 on success, -1 if step_hz cannot be made with a legal 16-bit period
 * and an active pulse of at least min_pulse_us. step_hz == 0 fails:
 * the caller releases the pin instead of asking for a 0 Hz PWM. */
int motor_pwm_timing(uint32_t timclk_hz, uint32_t step_hz,
                     uint32_t min_pulse_us, motor_pwm_timing_t *out);

/* Fixed 1 MHz tick (PSC stays put while the rate changes). step_hz below
 * 16 does not fit in a 16-bit ARR. Returns 0 on success. */
int motor_pwm_1mhz_timing(uint32_t timclk_hz, uint32_t step_hz,
                          motor_pwm_timing_t *out);

/* rpm * 100. 2000 Hz at 4000 pulses/rev is 3000 (30.00 rpm). */
uint32_t motor_hz_to_rpm_x100(uint32_t step_hz, uint32_t pulses_per_rev);

#endif /* MOTOR_PWM_H */
