#include "motor_pwm.h"

uint32_t motor_hz_to_rpm_x100(uint32_t step_hz, uint32_t pulses_per_rev)
{
  if (pulses_per_rev == 0u) {
    return 0u;
  }
  return (uint32_t)(((uint64_t)step_hz * 6000ull) / pulses_per_rev);
}

int motor_pwm_timing(uint32_t timclk_hz, uint32_t step_hz,
                     uint32_t min_pulse_us, motor_pwm_timing_t *out)
{
  uint64_t ticks;
  uint64_t min_pulse_ticks;
  uint32_t div;
  uint32_t arr1;
  uint32_t ccr;

  if (out == 0 || timclk_hz == 0u || step_hz == 0u) {
    return -1;
  }

  ticks = (uint64_t)timclk_hz / step_hz;
  if (ticks < 2ull || ticks > (65536ull * 65536ull)) {
    return -1;
  }

  min_pulse_ticks = ((uint64_t)timclk_hz * min_pulse_us) / 1000000ull;
  if (min_pulse_us > 0u && min_pulse_ticks == 0ull) {
    min_pulse_ticks = 1ull;
  }
  /* ~50% duty: the active half of the period is the pulse. */
  if (ticks / 2ull < min_pulse_ticks) {
    return -1;
  }

  div = (uint32_t)((ticks + 65535ull) / 65536ull);
  if (div == 0u) {
    div = 1u;
  }
  if (div > 65536u) {
    return -1;
  }

  arr1 = (uint32_t)(ticks / div);
  if (arr1 < 2u || arr1 > 65536u) {
    return -1;
  }

  ccr = arr1 / 2u;
  if (ccr == 0u || (uint64_t)ccr * div < min_pulse_ticks) {
    return -1;
  }

  out->psc = (uint16_t)(div - 1u);
  out->arr = (uint16_t)(arr1 - 1u);
  out->ccr = (uint16_t)ccr;
  out->period_ticks = div * arr1;
  out->pulse_ticks = div * ccr;
  return 0;
}

int motor_pwm_1mhz_timing(uint32_t timclk_hz, uint32_t step_hz,
                          motor_pwm_timing_t *out)
{
  uint32_t div;
  uint32_t arr1;
  uint32_t ccr;

  if (out == 0 || timclk_hz < 1000000u || step_hz < 16u) {
    return -1;
  }
  div = timclk_hz / 1000000u;
  if (div == 0u || div > 65536u) {
    return -1;
  }
  arr1 = 1000000u / step_hz;
  if (arr1 < 2u || arr1 > 65536u) {
    return -1;
  }
  ccr = arr1 / 2u;
  if (ccr < 10u) {
    return -1;
  }
  out->psc = (uint16_t)(div - 1u);
  out->arr = (uint16_t)(arr1 - 1u);
  out->ccr = (uint16_t)ccr;
  out->period_ticks = div * arr1;
  out->pulse_ticks = div * ccr;
  return 0;
}
