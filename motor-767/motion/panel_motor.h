/* Panel-driven transport for the iSV57T step/direction drive.
 *
 * No STM32 types. Core/ samples B1 and ALM, drains the UART4 ring into
 * panel_motor_rx_byte(), and calls panel_motor_tick() once per millisecond.
 * The same file is what the host tests exercise.
 *
 * Host tests account pulses here (step_hz added each millisecond). On the
 * board, TIM13's update IRQ counts the pulses that actually went out, and
 * panel_motor_hw_sync() copies that position in. A STEP move stops when
 * the count reaches |frames| * PULSES_PER_FRAME.
 */
#ifndef PANEL_MOTOR_H
#define PANEL_MOTOR_H

#include "link_frame.h"

#include <stdint.h>

#define PULSES_PER_FRAME         250u
#define MOTOR_PULSES_PER_REV     4000u
#define FAST_WIND_MULTIPLIER     4u
#define MOTOR_MAX_STEP_HZ        24000u   /* 360 rpm at 4000 pulses/rev */
#define MOTOR_STEP_HZ            1500u    /* one-frame jog: 22.5 rpm     */
#define MOTOR_ACCEL_HZ_PER_MS    6u       /* 16 -> 6000 Hz, then 6 Hz each ms */
#define MOTOR_MIN_STEP_HZ        16u      /* 1 MHz tick, 16-bit ARR */
#define MOTOR_DIR_SETUP_MS       1u       /* >= 5 us before TIM13 restarts */
#define MOTOR_SEQ_DUP_MS         100u     /* panel repeats a seq within this */
#define MOTOR_TENSION_MS         1000u
#define MOTOR_BUTTON_DEBOUNCE_MS 30u
#define MOTOR_TELEM_PERIOD_MS    100u
#define MOTOR_STEP_FRAMES_MAX    100
#define BENCH_SIM_TENSION        1

/* 0: a reel alarm stops and latches only that reel. The other reel
 * keeps running. Required for bench isolation while Reel 2 alarms
 * either way it is wired.
 * 1: either alarm stops and latches both reels. Set this to 1 before
 * real film runs, so one drive fault cannot leave the other reel pulling. */
#ifndef REEL_ALARMS_LINKED
#define REEL_ALARMS_LINKED       0
#endif

typedef enum {
  MOTOR_DIR_FWD = 0,
  MOTOR_DIR_REV = 1
} motor_dir_t;

typedef enum {
  MOTOR_PHASE_STOPPED = 0,
  MOTOR_PHASE_DIR_SETUP,
  MOTOR_PHASE_MOVING
} motor_phase_t;

typedef struct {
  link_parser_t parser;

  /* Latest PANEL_STATE, after fps/transport sanitising. */
  uint8_t link_seen;
  uint8_t link_alive;
  uint32_t link_age_ms;
  /* Good PANEL_STATE frames, mod 256. Echoed in TELEMETRY. */
  uint8_t panel_rx;
  /* Set when the link drops. Cleared only by a later PANEL_STATE whose
   * transport is STOP, so a reconnect cannot resume the old run. */
  uint8_t link_hold;
  /* Lamp on, or tension released, while the panel asked for motion
   * or the shaft was still busy. Cleared only by STOP. */
  uint8_t interlock_hold;
  uint32_t time_ms;
  uint8_t panel_transport;
  uint8_t panel_flags;
  uint8_t fps_set;
  int16_t framing;
  uint16_t exposure;
  uint8_t tension_req;
  uint8_t lamp;

  /* Bench tension: taut only after MOTOR_TENSION_MS of a live request. */
  uint8_t tension_taut;
  uint32_t tension_ms;

  /* STEP and COUNTER_RESET. A repeat of the last seq is dropped. */
  uint8_t have_step_seq;
  uint8_t last_step_seq;
  uint32_t last_step_ms;
  uint8_t have_reset_seq;
  uint8_t last_reset_seq;
  uint32_t last_reset_ms;
  uint8_t step_pending;
  uint8_t step_pending_dir;
  uint32_t step_pending_pulses;
  uint8_t step_active;
  uint8_t step_dir;
  uint32_t step_left;
  uint32_t step_goal;

  /* Operator B1 hold: stays stopped until the panel sends STOP or PAUSE. */
  uint8_t local_hold;
  uint8_t debounced_down;
  uint32_t debounce_ms;

  uint8_t fault_latched; /* either reel latched */
  uint8_t alarm;         /* either reel latched; status line `alm` */
  uint8_t alarm1;        /* raw PF14 level, 1 = pin high */
  uint8_t alarm2;        /* raw PE4 level, 1 = pin high */
  uint8_t lat1;
  uint8_t lat2;
  uint8_t alm1_on;
  uint8_t alm2_on;
  uint8_t alm1_invert;
  uint8_t alm2_invert;
  uint8_t reel1_pulses;
  uint8_t reel2_pulses;
  uint8_t feed_wind;
  uint8_t takeup_wind;
  uint8_t wind_refuse;
  uint8_t wind_ack_due;
  uint8_t wind_ack_seq;
  uint8_t wind_ack_accepted;
  uint8_t wind_ack_reason;

  motor_phase_t phase;
  motor_dir_t dir;
  uint32_t step_hz;
  uint32_t pulse_acc;
  int32_t pulse_pos;
  int32_t frame_origin;
  /* Set on the board. The frame counter and STEP finish then follow TIM13. */
  uint8_t use_hw_pulses;
  uint8_t hw_step_done;
  uint32_t hw_step_pulses;
  uint8_t setup_left;
  uint8_t committed_transport;

  /* Outputs the HAL layer applies after every tick. */
  uint8_t pulses_enabled;
  uint8_t dir_asserted;
  uint8_t transport;
  int32_t frame;
  uint16_t fps_x100;
  uint16_t telem_flags;
  uint8_t telem_due;
  uint8_t telem_div;
} panel_motor_t;

void panel_motor_init(panel_motor_t *m);
void panel_motor_rx_byte(panel_motor_t *m, uint8_t byte);
void panel_motor_rx_reset(panel_motor_t *m);

/* One millisecond. button_down and alarm_high are raw levels (1 = true). */
void panel_motor_tick(panel_motor_t *m, uint8_t button_down, uint8_t alarm_high);
void panel_motor_tick_alarms(panel_motor_t *m, uint8_t button_down,
                             uint8_t alarm1_high, uint8_t alarm2_high);

/* 1 accepted, 0 refused. seq is echoed on the UART4 WIND_ACK.
 * from_link 1 queues that ACK; console requests leave wind_ack_due clear. */
uint8_t panel_motor_request_wind(panel_motor_t *m, uint8_t seq,
                                 uint8_t feed_wind, uint8_t takeup_wind,
                                 uint8_t from_link);
/* reel is 1 or 2. on 0 ignores that input. invert 1 means low = alarm.
 * Turning a reel off clears its latch. RAM only; reboot restores on/normal. */
void panel_motor_set_alarm_cfg(panel_motor_t *m, uint8_t reel, uint8_t on,
                               uint8_t invert);
const char *panel_motor_alarm_cfg_text(const panel_motor_t *m);
uint8_t panel_motor_encode_wind_ack(const panel_motor_t *m, uint8_t *dst, uint8_t dst_cap);
const char *panel_motor_wind_text(const panel_motor_t *m);

/* Board only. pos is the signed TIM13 pulse count, step_pulses is the
 * count for the current STEP, and step_done is 1 once that STEP hit
 * its hardware budget. */
void panel_motor_hw_sync(panel_motor_t *m, int32_t pos, uint32_t step_pulses,
                         uint8_t step_done);

/* Current TELEMETRY frame (SOF .. crc). Returns the byte count, or 0. */
uint8_t panel_motor_encode_telemetry(const panel_motor_t *m, uint8_t *dst, uint8_t dst_cap);

const char *panel_motor_transport_name(uint8_t transport);

#endif /* PANEL_MOTOR_H */
