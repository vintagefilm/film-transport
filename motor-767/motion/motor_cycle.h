/* Bench-cycle state machine for the iSV57T step/direction drive.
 *
 * No STM32 types live here. Core/Src/motor_hw.c is the only HAL side:
 * it samples the button and ALM, calls motor_cycle_tick() once per
 * millisecond, and applies pulses_enabled / dir / the lamps.
 *
 * The panel link (../common/link_protocol.h) is the next change. It
 * should drive this same struct — pulses_enabled is the MOTOR lamp,
 * and a lost link should take the same path as a B1 stop. Keep this
 * file free of UART and GPIO so the host tests still cover it.
 */
#ifndef MOTOR_CYCLE_H
#define MOTOR_CYCLE_H

#include <stdint.h>

/* iSV57T-180S factory pulse rate. 30 rpm * 4000 / 60 = 2000 step/s. */
#define MOTOR_PULSES_PER_REV      4000u
#define MOTOR_TARGET_RPM          30u
#define MOTOR_TARGET_STEP_HZ      ((MOTOR_TARGET_RPM * MOTOR_PULSES_PER_REV) / 60u)
#define MOTOR_RAMP_MS             1000u
#define MOTOR_RUN_MS              3000u
#define MOTOR_PAUSE_MS            1000u
#define MOTOR_DIR_SETUP_MS        1u
#define MOTOR_BUTTON_DEBOUNCE_MS  30u

typedef enum {
  MOTOR_PHASE_STOPPED = 0,
  MOTOR_PHASE_DIR_SETUP,   /* pulses off, direction already set          */
  MOTOR_PHASE_RAMP_UP,     /* linear 0 -> target_step_hz                 */
  MOTOR_PHASE_RUN,         /* hold target_step_hz                        */
  MOTOR_PHASE_RAMP_DOWN,   /* linear target -> 0, then pause and reverse */
  MOTOR_PHASE_PAUSE,       /* pulses off, next direction already set     */
  MOTOR_PHASE_RAMP_STOP,   /* linear current -> 0, then stay stopped     */
  MOTOR_PHASE_FAULT        /* ALM latched, pulses forced off             */
} motor_phase_t;

typedef enum {
  MOTOR_DIR_FWD = 0,
  MOTOR_DIR_REV = 1
} motor_dir_t;

typedef struct {
  uint32_t pulses_per_rev;     /* DIP setting on the drive, default 4000 */
  uint32_t target_step_hz;     /* 2000 = 30 rpm at 4000 pulses/rev       */
  uint32_t ramp_ms;            /* ramp up, ramp down, and ramp-stop      */
  uint32_t run_ms;             /* hold at target, each direction         */
  uint32_t pause_ms;           /* dwell between directions               */
  uint32_t dir_setup_ms;       /* pulses stay off after a direction set  */
  uint32_t button_debounce_ms; /* stable level before a press counts     */
} motor_cycle_cfg_t;

typedef struct {
  motor_cycle_cfg_t cfg;

  /* Outputs. The HAL layer reads these after every tick. */
  motor_phase_t phase;
  motor_dir_t dir;
  uint32_t step_hz;          /* 0 means the pulse pin must be released   */
  uint8_t pulses_enabled;    /* 1: hardware PWM may run                  */
  uint8_t dir_asserted;      /* 1: drive DIR to dir; 0: release the pin  */
  uint8_t running;           /* LD2: bench cycle in progress             */
  uint8_t fault_latched;     /* LD3: ALM seen, held until B1 clears it   */
  uint8_t alarm;             /* live ALM input, 1 = fault (pin high)     */
  uint32_t phase_ms;         /* milliseconds already spent in phase      */

  /* Used by the ramp math and the tests. Not a hardware register. */
  uint32_t stop_from_hz;
  uint8_t stop_requested;
  uint8_t debounced_down;
  uint32_t debounce_ms;
  uint8_t pending_valid;
  motor_phase_t pending_phase;
  uint8_t pending_flip_dir;
} motor_cycle_t;

motor_cycle_cfg_t motor_cycle_default_cfg(void);
void motor_cycle_init(motor_cycle_t *m, const motor_cycle_cfg_t *cfg);

/* One millisecond. button_down and alarm_high are raw levels (1 = true).
 * A press is a rising edge after button_debounce_ms of high. */
void motor_cycle_tick(motor_cycle_t *m, uint8_t button_down, uint8_t alarm_high);

const char *motor_cycle_phase_name(motor_phase_t phase);

/* rpm * 100. 2000 Hz at 4000 pulses/rev is 3000 (30.00 rpm). */
uint32_t motor_hz_to_rpm_x100(uint32_t step_hz, uint32_t pulses_per_rev);

#endif /* MOTOR_CYCLE_H */
