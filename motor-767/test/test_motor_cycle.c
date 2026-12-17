/* Host tests for the bench cycle and the TIM1 pulse-timing math. */
#include "motor_cycle.h"
#include "motor_pwm.h"

#include <stdio.h>
#include <stdlib.h>

static int failures;

#define CHECK(cond)                                                          \
  do {                                                                       \
    if (!(cond)) {                                                           \
      fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);        \
      failures++;                                                            \
    }                                                                        \
  } while (0)

static void settle_released(motor_cycle_t *m)
{
  uint32_t i;
  for (i = 0; i < m->cfg.button_debounce_ms + 2u; i++) {
    motor_cycle_tick(m, 0, 0);
  }
}

static void press_edge(motor_cycle_t *m, uint8_t alarm)
{
  uint32_t i;
  for (i = 0; i < m->cfg.button_debounce_ms; i++) {
    motor_cycle_tick(m, 1, alarm);
  }
}

static void test_boot_and_debounce(void)
{
  motor_cycle_t m;
  motor_cycle_cfg_t cfg = motor_cycle_default_cfg();
  uint32_t i;

  motor_cycle_init(&m, &cfg);
  CHECK(m.phase == MOTOR_PHASE_STOPPED);
  CHECK(m.step_hz == 0u);
  CHECK(m.pulses_enabled == 0u);
  CHECK(m.fault_latched == 0u);
  CHECK(m.running == 0u);
  CHECK(m.dir_asserted == 0u);
  CHECK(m.dir == MOTOR_DIR_FWD);
  CHECK(MOTOR_TARGET_STEP_HZ == 2000u);
  CHECK(motor_hz_to_rpm_x100(2000u, 4000u) == 3000u);
  CHECK(motor_hz_to_rpm_x100(1000u, 4000u) == 1500u);
  CHECK(motor_hz_to_rpm_x100(2u, 4000u) == 3u);

  motor_cycle_tick(&m, 0, 0);
  CHECK(m.phase == MOTOR_PHASE_STOPPED);
  CHECK(m.pulses_enabled == 0u);

  for (i = 0; i < cfg.button_debounce_ms - 1u; i++) {
    motor_cycle_tick(&m, 1, 0);
    CHECK(m.phase == MOTOR_PHASE_STOPPED);
  }
  motor_cycle_tick(&m, 0, 0);
  for (i = 0; i < 10u; i++) {
    motor_cycle_tick(&m, (uint8_t)(i & 1u), 0);
  }
  CHECK(m.phase == MOTOR_PHASE_STOPPED);
  CHECK(m.pulses_enabled == 0u);
}

static void test_forward_reverse_cycle(void)
{
  motor_cycle_t m;
  motor_cycle_cfg_t cfg = motor_cycle_default_cfg();
  uint32_t k;
  uint32_t target = cfg.target_step_hz;
  uint32_t ramp = cfg.ramp_ms;
  motor_dir_t prev_dir;
  uint8_t prev_pulses;
  int flips = 0;

  motor_cycle_init(&m, &cfg);
  press_edge(&m, 0);
  CHECK(m.phase == MOTOR_PHASE_DIR_SETUP);
  CHECK(m.dir == MOTOR_DIR_FWD);
  CHECK(m.pulses_enabled == 0u);
  CHECK(m.dir_asserted == 1u);
  CHECK(m.phase_ms == cfg.dir_setup_ms);

  prev_dir = m.dir;
  prev_pulses = m.pulses_enabled;

  /* One forward half: setup already consumed, then ramp, run, down, pause. */
  motor_cycle_tick(&m, 1, 0);
  CHECK(m.phase == MOTOR_PHASE_RAMP_UP);

  for (k = 1; k <= ramp; k++) {
    CHECK(m.phase == MOTOR_PHASE_RAMP_UP);
    CHECK(m.dir == MOTOR_DIR_FWD);
    CHECK(m.phase_ms == k);
    CHECK(m.step_hz == (target * k) / ramp);
    CHECK(m.pulses_enabled == (m.step_hz > 0u));
    CHECK(m.running == 1u);
    if (m.dir != prev_dir) {
      CHECK(m.pulses_enabled == 0u);
      CHECK(prev_pulses == 0u);
      flips++;
    }
    prev_dir = m.dir;
    prev_pulses = m.pulses_enabled;
    motor_cycle_tick(&m, 1, 0);
  }
  CHECK(m.phase == MOTOR_PHASE_RUN);
  CHECK(m.step_hz == target);

  for (k = 1; k <= cfg.run_ms; k++) {
    CHECK(m.phase == MOTOR_PHASE_RUN);
    CHECK(m.dir == MOTOR_DIR_FWD);
    CHECK(m.step_hz == target);
    CHECK(m.pulses_enabled == 1u);
    CHECK(m.phase_ms == k);
    prev_dir = m.dir;
    prev_pulses = m.pulses_enabled;
    motor_cycle_tick(&m, 1, 0);
  }
  CHECK(m.phase == MOTOR_PHASE_RAMP_DOWN);

  for (k = 1; k <= ramp; k++) {
    CHECK(m.phase == MOTOR_PHASE_RAMP_DOWN);
    CHECK(m.dir == MOTOR_DIR_FWD);
    CHECK(m.step_hz == (target * (ramp - k)) / ramp);
    CHECK(m.pulses_enabled == (m.step_hz > 0u));
    prev_dir = m.dir;
    prev_pulses = m.pulses_enabled;
    motor_cycle_tick(&m, 1, 0);
  }
  CHECK(m.phase == MOTOR_PHASE_PAUSE);
  CHECK(m.dir == MOTOR_DIR_REV);
  CHECK(m.pulses_enabled == 0u);
  CHECK(prev_pulses == 0u);
  flips++;

  for (k = 1; k <= cfg.pause_ms; k++) {
    CHECK(m.phase == MOTOR_PHASE_PAUSE);
    CHECK(m.dir == MOTOR_DIR_REV);
    CHECK(m.pulses_enabled == 0u);
    CHECK(m.step_hz == 0u);
    /* The whole pause is DIR setup for the reverse ramp. */
    CHECK(m.dir_asserted == 1u);
    prev_dir = m.dir;
    prev_pulses = m.pulses_enabled;
    motor_cycle_tick(&m, 1, 0);
  }
  CHECK(m.phase == MOTOR_PHASE_RAMP_UP);
  CHECK(m.dir == MOTOR_DIR_REV);

  for (k = 1; k <= ramp; k++) {
    CHECK(m.phase == MOTOR_PHASE_RAMP_UP);
    CHECK(m.dir == MOTOR_DIR_REV);
    CHECK(m.step_hz == (target * k) / ramp);
    motor_cycle_tick(&m, 1, 0);
  }
  for (k = 1; k <= cfg.run_ms; k++) {
    CHECK(m.phase == MOTOR_PHASE_RUN);
    CHECK(m.dir == MOTOR_DIR_REV);
    CHECK(m.step_hz == target);
    CHECK(m.pulses_enabled == 1u);
    motor_cycle_tick(&m, 1, 0);
  }
  for (k = 1; k <= ramp; k++) {
    CHECK(m.dir == MOTOR_DIR_REV);
    motor_cycle_tick(&m, 1, 0);
  }
  CHECK(m.phase == MOTOR_PHASE_PAUSE);
  CHECK(m.dir == MOTOR_DIR_FWD);
  CHECK(m.pulses_enabled == 0u);

  for (k = 1; k <= cfg.pause_ms; k++) {
    CHECK(m.phase == MOTOR_PHASE_PAUSE);
    CHECK(m.pulses_enabled == 0u);
    motor_cycle_tick(&m, 1, 0);
  }
  CHECK(m.phase == MOTOR_PHASE_RAMP_UP);
  CHECK(m.dir == MOTOR_DIR_FWD);
  CHECK(flips >= 1);
}

static void test_button_ramp_stop(void)
{
  motor_cycle_t m;
  motor_cycle_cfg_t cfg = motor_cycle_default_cfg();
  uint32_t k;
  uint32_t from_hz;
  uint32_t prev_hz;

  motor_cycle_init(&m, &cfg);
  press_edge(&m, 0);
  /* Leave setup and take 400 ms of the forward ramp. */
  motor_cycle_tick(&m, 1, 0);
  CHECK(m.phase == MOTOR_PHASE_RAMP_UP);
  for (k = 1; k < 400u; k++) {
    motor_cycle_tick(&m, 1, 0);
  }
  CHECK(m.phase == MOTOR_PHASE_RAMP_UP);
  CHECK(m.step_hz == (cfg.target_step_hz * 400u) / cfg.ramp_ms);
  from_hz = m.step_hz;

  settle_released(&m);
  CHECK(m.phase == MOTOR_PHASE_RAMP_UP || m.phase == MOTOR_PHASE_RUN);

  /* Recompute the speed we will stop from: the level just before the edge. */
  for (k = 0; k < cfg.button_debounce_ms - 1u; k++) {
    motor_cycle_tick(&m, 1, 0);
  }
  from_hz = m.step_hz;
  prev_hz = from_hz;
  motor_cycle_tick(&m, 1, 0);
  CHECK(m.phase == MOTOR_PHASE_RAMP_STOP);
  CHECK(m.dir == MOTOR_DIR_FWD);
  CHECK(m.phase_ms == 1u);
  CHECK(m.step_hz == (from_hz * (cfg.ramp_ms - 1u)) / cfg.ramp_ms);

  for (k = 1; k <= cfg.ramp_ms; k++) {
    CHECK(m.phase == MOTOR_PHASE_RAMP_STOP);
    CHECK(m.dir == MOTOR_DIR_FWD);
    CHECK(m.step_hz <= prev_hz);
    prev_hz = m.step_hz;
    motor_cycle_tick(&m, 1, 0);
  }
  CHECK(m.phase == MOTOR_PHASE_STOPPED);
  CHECK(m.pulses_enabled == 0u);
  CHECK(m.running == 0u);
  CHECK(m.dir_asserted == 0u);
  CHECK(m.fault_latched == 0u);

  for (k = 0; k < 500u; k++) {
    motor_cycle_tick(&m, 1, 0);
    CHECK(m.phase == MOTOR_PHASE_STOPPED);
    CHECK(m.pulses_enabled == 0u);
  }
}

static void test_stop_from_pause_is_immediate(void)
{
  motor_cycle_t m;
  motor_cycle_cfg_t cfg = motor_cycle_default_cfg();
  uint32_t k;

  motor_cycle_init(&m, &cfg);
  press_edge(&m, 0);
  /* Run out the forward half until the pause. */
  for (k = 0; k < cfg.dir_setup_ms + cfg.ramp_ms + cfg.run_ms + cfg.ramp_ms; k++) {
    motor_cycle_tick(&m, 1, 0);
  }
  CHECK(m.phase == MOTOR_PHASE_PAUSE);
  CHECK(m.step_hz == 0u);
  CHECK(m.dir == MOTOR_DIR_REV);

  settle_released(&m);
  CHECK(m.phase == MOTOR_PHASE_PAUSE);
  press_edge(&m, 0);
  CHECK(m.phase == MOTOR_PHASE_STOPPED);
  CHECK(m.pulses_enabled == 0u);
  CHECK(m.dir == MOTOR_DIR_REV);
  CHECK(m.dir_asserted == 0u);
}

static void test_alarm_latch(void)
{
  motor_cycle_t m;
  motor_cycle_cfg_t cfg = motor_cycle_default_cfg();
  uint32_t k;

  motor_cycle_init(&m, &cfg);
  /* ALM high at boot latches, and does not run the motor. */
  motor_cycle_tick(&m, 0, 1);
  CHECK(m.phase == MOTOR_PHASE_FAULT);
  CHECK(m.fault_latched == 1u);
  CHECK(m.pulses_enabled == 0u);
  CHECK(m.running == 0u);
  CHECK(m.alarm == 1u);

  press_edge(&m, 1);
  CHECK(m.phase == MOTOR_PHASE_FAULT);
  CHECK(m.fault_latched == 1u);

  settle_released(&m);
  /* ALM still high: the press is ignored. */
  for (k = 0; k < cfg.button_debounce_ms; k++) {
    motor_cycle_tick(&m, 1, 1);
  }
  CHECK(m.fault_latched == 1u);
  CHECK(m.phase == MOTOR_PHASE_FAULT);

  settle_released(&m);
  /* ALM low: this press only clears the latch. */
  press_edge(&m, 0);
  CHECK(m.fault_latched == 0u);
  CHECK(m.phase == MOTOR_PHASE_STOPPED);
  CHECK(m.pulses_enabled == 0u);
  CHECK(m.running == 0u);

  for (k = 0; k < 100u; k++) {
    motor_cycle_tick(&m, 1, 0);
    CHECK(m.phase == MOTOR_PHASE_STOPPED);
  }

  settle_released(&m);
  press_edge(&m, 0);
  CHECK(m.phase == MOTOR_PHASE_DIR_SETUP);
  CHECK(m.fault_latched == 0u);

  /* Cut pulses on the same tick ALM rises, from inside the run. */
  motor_cycle_tick(&m, 1, 0);
  while (m.phase != MOTOR_PHASE_RUN && m.phase != MOTOR_PHASE_FAULT) {
    motor_cycle_tick(&m, 1, 0);
  }
  CHECK(m.phase == MOTOR_PHASE_RUN);
  CHECK(m.pulses_enabled == 1u);
  motor_cycle_tick(&m, 1, 1);
  CHECK(m.phase == MOTOR_PHASE_FAULT);
  CHECK(m.pulses_enabled == 0u);
  CHECK(m.step_hz == 0u);
  CHECK(m.fault_latched == 1u);
  CHECK(m.running == 0u);

  for (k = 0; k < 200u; k++) {
    motor_cycle_tick(&m, 1, 0);
    CHECK(m.phase == MOTOR_PHASE_FAULT);
    CHECK(m.pulses_enabled == 0u);
    CHECK(m.alarm == 0u);
  }
}

static void test_dir_never_changes_while_pulsing(void)
{
  motor_cycle_t m;
  motor_cycle_cfg_t cfg = motor_cycle_default_cfg();
  motor_dir_t prev_dir;
  uint8_t prev_pulses;
  uint32_t i;
  uint32_t pulsed = 0u;

  motor_cycle_init(&m, &cfg);
  prev_dir = m.dir;
  prev_pulses = 0u;
  press_edge(&m, 0);

  for (i = 0; i < 13000u; i++) {
    if (m.dir != prev_dir) {
      CHECK(prev_pulses == 0u);
      CHECK(m.pulses_enabled == 0u);
    }
    if (m.pulses_enabled) {
      pulsed++;
      CHECK(m.step_hz > 0u);
      CHECK(m.fault_latched == 0u);
    } else {
      CHECK(m.step_hz == 0u);
    }
    prev_dir = m.dir;
    prev_pulses = m.pulses_enabled;
    motor_cycle_tick(&m, 1, 0);
  }
  CHECK(pulsed > 1000u);
}

static void test_pwm_timing(void)
{
  motor_pwm_timing_t t;
  uint32_t clk = MOTOR_TIMCLK_HZ;
  uint64_t period_us;
  uint64_t pulse_us;

  CHECK(motor_pwm_timing(clk, 0u, 10u, &t) != 0);
  CHECK(motor_pwm_timing(clk, 2000u, 10u, 0) != 0);
  CHECK(motor_pwm_timing(0u, 2000u, 10u, &t) != 0);

  CHECK(motor_pwm_timing(clk, 2000u, 10u, &t) == 0);
  CHECK(t.period_ticks == clk / 2000u);
  CHECK(t.arr <= 65535u);
  CHECK(t.ccr > 0u);
  /* ~50% : active ticks are half the period, integer truncation only. */
  CHECK(t.pulse_ticks * 2u == t.period_ticks || t.pulse_ticks * 2u + (t.psc + 1u) == t.period_ticks);
  pulse_us = ((uint64_t)t.pulse_ticks * 1000000ull) / clk;
  period_us = ((uint64_t)t.period_ticks * 1000000ull) / clk;
  CHECK(pulse_us >= 10u);
  CHECK(period_us == 500u);
  CHECK(pulse_us >= 240u && pulse_us <= 260u);

  CHECK(motor_pwm_timing(clk, 2u, 10u, &t) == 0);
  CHECK(t.arr <= 65535u);
  CHECK(((uint64_t)t.pulse_ticks * 1000000ull) / clk >= 10u);
  /* Actual step rate stays on the requested 2 Hz, within one count. */
  CHECK(t.period_ticks <= clk / 2u);
  CHECK(t.period_ticks + (uint32_t)t.psc + 1u > clk / 2u);

  /* 50 kHz is a 20 us period, so a 10 us pulse still fits. 80 kHz does not. */
  CHECK(motor_pwm_timing(clk, 50000u, 10u, &t) == 0);
  CHECK(((uint64_t)t.pulse_ticks * 1000000ull) / clk >= 10u);
  CHECK(motor_pwm_timing(clk, 80000u, 10u, &t) != 0);
}

int main(void)
{
  test_boot_and_debounce();
  test_forward_reverse_cycle();
  test_button_ramp_stop();
  test_stop_from_pause_is_immediate();
  test_alarm_latch();
  test_dir_never_changes_while_pulsing();
  test_pwm_timing();

  if (failures != 0) {
    fprintf(stderr, "%d check(s) failed\n", failures);
    return 1;
  }
  printf("motor-767 host tests passed\n");
  return 0;
}
