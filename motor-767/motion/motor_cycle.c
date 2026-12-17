#include "motor_cycle.h"

#include <string.h>

motor_cycle_cfg_t motor_cycle_default_cfg(void)
{
  motor_cycle_cfg_t cfg;
  cfg.pulses_per_rev = MOTOR_PULSES_PER_REV;
  cfg.target_step_hz = MOTOR_TARGET_STEP_HZ;
  cfg.ramp_ms = MOTOR_RAMP_MS;
  cfg.run_ms = MOTOR_RUN_MS;
  cfg.pause_ms = MOTOR_PAUSE_MS;
  cfg.dir_setup_ms = MOTOR_DIR_SETUP_MS;
  cfg.button_debounce_ms = MOTOR_BUTTON_DEBOUNCE_MS;
  return cfg;
}

const char *motor_cycle_phase_name(motor_phase_t phase)
{
  switch (phase) {
  case MOTOR_PHASE_STOPPED:   return "STOPPED";
  case MOTOR_PHASE_DIR_SETUP: return "DIR_SETUP";
  case MOTOR_PHASE_RAMP_UP:   return "RAMP_UP";
  case MOTOR_PHASE_RUN:       return "RUN";
  case MOTOR_PHASE_RAMP_DOWN: return "RAMP_DOWN";
  case MOTOR_PHASE_PAUSE:     return "PAUSE";
  case MOTOR_PHASE_RAMP_STOP: return "RAMP_STOP";
  case MOTOR_PHASE_FAULT:     return "FAULT";
  default:                    return "UNKNOWN";
  }
}

uint32_t motor_hz_to_rpm_x100(uint32_t step_hz, uint32_t pulses_per_rev)
{
  if (pulses_per_rev == 0u) {
    return 0u;
  }
  return (uint32_t)(((uint64_t)step_hz * 6000ull) / pulses_per_rev);
}

void motor_cycle_init(motor_cycle_t *m, const motor_cycle_cfg_t *cfg)
{
  memset(m, 0, sizeof(*m));
  if (cfg != 0) {
    m->cfg = *cfg;
  }
  m->phase = MOTOR_PHASE_STOPPED;
  m->dir = MOTOR_DIR_FWD;
}

static uint32_t phase_duration(const motor_cycle_t *m)
{
  switch (m->phase) {
  case MOTOR_PHASE_DIR_SETUP: return m->cfg.dir_setup_ms;
  case MOTOR_PHASE_RAMP_UP:   return m->cfg.ramp_ms;
  case MOTOR_PHASE_RUN:       return m->cfg.run_ms;
  case MOTOR_PHASE_RAMP_DOWN: return m->cfg.ramp_ms;
  case MOTOR_PHASE_PAUSE:     return m->cfg.pause_ms;
  case MOTOR_PHASE_RAMP_STOP: return m->cfg.ramp_ms;
  default:                    return 0u;
  }
}

static void clear_pending(motor_cycle_t *m)
{
  m->pending_valid = 0u;
  m->pending_flip_dir = 0u;
}

static void enter_phase(motor_cycle_t *m, motor_phase_t phase)
{
  m->phase = phase;
  m->phase_ms = 0u;
}

static void schedule(motor_cycle_t *m, motor_phase_t next, uint8_t flip_dir)
{
  m->pending_valid = 1u;
  m->pending_phase = next;
  m->pending_flip_dir = flip_dir;
}

static void latch_fault(motor_cycle_t *m)
{
  m->fault_latched = 1u;
  m->stop_requested = 0u;
  m->step_hz = 0u;
  m->pulses_enabled = 0u;
  clear_pending(m);
  enter_phase(m, MOTOR_PHASE_FAULT);
}

static void publish(motor_cycle_t *m)
{
  uint32_t hz = 0u;
  uint32_t ramp = m->cfg.ramp_ms;
  uint32_t target = m->cfg.target_step_hz;

  m->fault_latched = m->fault_latched ? 1u : 0u;
  m->running = (m->phase != MOTOR_PHASE_STOPPED && m->phase != MOTOR_PHASE_FAULT) ? 1u : 0u;
  m->dir_asserted = m->running;

  if (ramp > 0u) {
    switch (m->phase) {
    case MOTOR_PHASE_RAMP_UP:
      hz = (uint32_t)(((uint64_t)target * m->phase_ms) / ramp);
      break;
    case MOTOR_PHASE_RUN:
      hz = target;
      break;
    case MOTOR_PHASE_RAMP_DOWN:
    case MOTOR_PHASE_RAMP_STOP:
      if (m->phase_ms < ramp) {
        hz = (uint32_t)(((uint64_t)m->stop_from_hz * (ramp - m->phase_ms)) / ramp);
      }
      break;
    default:
      break;
    }
  }

  if (m->fault_latched || m->phase == MOTOR_PHASE_FAULT) {
    hz = 0u;
  }
  m->step_hz = hz;
  m->pulses_enabled = (hz > 0u) ? 1u : 0u;
}

static void apply_pending(motor_cycle_t *m)
{
  if (!m->pending_valid) {
    return;
  }
  if (m->pending_flip_dir) {
    /* Pulses were already off on the tick that scheduled this. */
    m->dir = (m->dir == MOTOR_DIR_FWD) ? MOTOR_DIR_REV : MOTOR_DIR_FWD;
  }
  enter_phase(m, m->pending_phase);
  clear_pending(m);
}

static void on_press(motor_cycle_t *m, uint8_t alarm_high)
{
  if (m->fault_latched) {
    /* B1 clears the latch only once ALM has gone back low, and does
     * not start the motor on that same press. */
    if (!alarm_high) {
      m->fault_latched = 0u;
      m->stop_requested = 0u;
      clear_pending(m);
      enter_phase(m, MOTOR_PHASE_STOPPED);
    }
    return;
  }

  if (m->phase == MOTOR_PHASE_STOPPED) {
    m->dir = MOTOR_DIR_FWD;
    m->stop_requested = 0u;
    m->stop_from_hz = 0u;
    clear_pending(m);
    enter_phase(m, MOTOR_PHASE_DIR_SETUP);
    return;
  }

  m->stop_requested = 1u;
}

static uint8_t debounce(motor_cycle_t *m, uint8_t button_down)
{
  uint8_t down = button_down ? 1u : 0u;
  if (down == m->debounced_down) {
    m->debounce_ms = 0u;
    return 0u;
  }
  m->debounce_ms++;
  if (m->cfg.button_debounce_ms == 0u || m->debounce_ms < m->cfg.button_debounce_ms) {
    return 0u;
  }
  m->debounced_down = down;
  m->debounce_ms = 0u;
  return down;
}

void motor_cycle_tick(motor_cycle_t *m, uint8_t button_down, uint8_t alarm_high)
{
  uint32_t dur;

  m->alarm = alarm_high ? 1u : 0u;

  if (alarm_high) {
    latch_fault(m);
  } else if (m->phase != MOTOR_PHASE_FAULT && m->phase != MOTOR_PHASE_STOPPED) {
    apply_pending(m);
  } else {
    clear_pending(m);
  }

  if (debounce(m, button_down)) {
    on_press(m, alarm_high ? 1u : 0u);
  }

  if (m->stop_requested && m->phase != MOTOR_PHASE_FAULT &&
      m->phase != MOTOR_PHASE_STOPPED && m->phase != MOTOR_PHASE_RAMP_STOP) {
    m->stop_requested = 0u;
    clear_pending(m);
    if (m->step_hz == 0u) {
      enter_phase(m, MOTOR_PHASE_STOPPED);
    } else {
      m->stop_from_hz = m->step_hz;
      enter_phase(m, MOTOR_PHASE_RAMP_STOP);
    }
  }

  if (m->phase == MOTOR_PHASE_STOPPED || m->phase == MOTOR_PHASE_FAULT) {
    publish(m);
    return;
  }

  dur = phase_duration(m);
  if (dur == 0u) {
    enter_phase(m, MOTOR_PHASE_STOPPED);
    publish(m);
    return;
  }

  m->phase_ms++;
  if (m->phase_ms >= dur) {
    switch (m->phase) {
    case MOTOR_PHASE_DIR_SETUP:
    case MOTOR_PHASE_PAUSE:
      schedule(m, MOTOR_PHASE_RAMP_UP, 0u);
      break;
    case MOTOR_PHASE_RAMP_UP:
      schedule(m, MOTOR_PHASE_RUN, 0u);
      break;
    case MOTOR_PHASE_RUN:
      m->stop_from_hz = m->cfg.target_step_hz;
      schedule(m, MOTOR_PHASE_RAMP_DOWN, 0u);
      break;
    case MOTOR_PHASE_RAMP_DOWN:
      schedule(m, MOTOR_PHASE_PAUSE, 1u);
      break;
    case MOTOR_PHASE_RAMP_STOP:
      schedule(m, MOTOR_PHASE_STOPPED, 0u);
      break;
    default:
      break;
    }
  }

  publish(m);
}
