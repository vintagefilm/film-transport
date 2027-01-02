#include "panel_motor.h"

#include <string.h>

static uint8_t fps_ok(uint8_t fps)
{
  static const uint8_t choices[] = LINK_FPS_CHOICES;
  unsigned i;

  for (i = 0; i < (unsigned)(sizeof choices / sizeof choices[0]); i++) {
    if (choices[i] == fps) {
      return 1u;
    }
  }
  return 0u;
}

static uint32_t clamp_hz(uint32_t hz)
{
  if (hz > MOTOR_MAX_STEP_HZ) {
    return MOTOR_MAX_STEP_HZ;
  }
  return hz;
}

static uint32_t play_hz(const panel_motor_t *m)
{
  return clamp_hz((uint32_t)m->fps_set * PULSES_PER_FRAME);
}

static uint32_t fast_hz(const panel_motor_t *m)
{
  return clamp_hz((uint32_t)m->fps_set * PULSES_PER_FRAME * FAST_WIND_MULTIPLIER);
}

static uint8_t motion_allowed(const panel_motor_t *m)
{
  return (m->link_alive && m->tension_taut && !m->lamp &&
          !(m->lat1 && m->lat2) && !m->local_hold && !m->link_hold &&
          !m->interlock_hold) ? 1u : 0u;
}

void panel_motor_init(panel_motor_t *m)
{
  memset(m, 0, sizeof(*m));
  link_parser_init(&m->parser);
  m->fps_set = LINK_FPS_DEFAULT;
  m->dir = MOTOR_DIR_FWD;
  m->feed_wind = LINK_WIND_A;
  m->takeup_wind = LINK_WIND_A;
  m->alm1_on = 1u;
  m->alm2_on = 1u;
  m->phase = MOTOR_PHASE_STOPPED;
  m->transport = LINK_TRANSPORT_STOP;
  m->committed_transport = LINK_TRANSPORT_STOP;
  /* A reset while the panel is already in PLAY must not start the film.
   * The first motion waits for a STOP frame, then a new run request. */
  m->link_hold = 1u;
}

void panel_motor_rx_reset(panel_motor_t *m)
{
  link_parser_init(&m->parser);
}

const char *panel_motor_transport_name(uint8_t transport)
{
  switch (transport) {
  case LINK_TRANSPORT_STOP:     return "STOP";
  case LINK_TRANSPORT_PAUSE:    return "PAUSE";
  case LINK_TRANSPORT_PLAY:     return "PLAY";
  case LINK_TRANSPORT_PLAY_REV: return "PLAY_REV";
  case LINK_TRANSPORT_FAST_FWD: return "FAST_FWD";
  case LINK_TRANSPORT_FAST_REV: return "FAST_REV";
  default:                      return "UNKNOWN";
  }
}

static void cancel_step(panel_motor_t *m)
{
  m->step_pending = 0u;
  m->step_active = 0u;
  m->step_left = 0u;
  m->step_pending_pulses = 0u;
}

static uint8_t shaft_busy(const panel_motor_t *m)
{
  return (m->step_hz > 0u || m->phase != MOTOR_PHASE_STOPPED ||
          m->step_active || m->step_pending) ? 1u : 0u;
}

static uint8_t moving_transport(uint8_t transport)
{
  return (transport == LINK_TRANSPORT_PLAY ||
          transport == LINK_TRANSPORT_PLAY_REV ||
          transport == LINK_TRANSPORT_FAST_FWD ||
          transport == LINK_TRANSPORT_FAST_REV) ? 1u : 0u;
}

static void apply_state(panel_motor_t *m, const link_panel_state_t *st)
{
  uint8_t new_lamp;
  uint8_t new_ten;

  if (st->version != (uint8_t)LINK_PROTOCOL_VERSION) {
    return;
  }
  m->link_seen = 1u;
  m->link_alive = 1u;
  m->link_age_ms = 0u;
  m->panel_rx++;
  new_lamp = (st->flags & LINK_PANEL_PREVIEW_LAMP) ? 1u : 0u;
  new_ten = (st->flags & LINK_PANEL_TENSION) ? 1u : 0u;
  /* Arm while the panel is asking for motion, even if the shaft is
   * still waiting on tension or the lamp. Otherwise lamp-off or
   * tension-on would start the film with no new command. */
  if ((shaft_busy(m) || moving_transport(st->transport) ||
       moving_transport(m->panel_transport)) &&
      ((new_lamp && !m->lamp) || (m->tension_req && !new_ten) ||
       (moving_transport(st->transport) && (new_lamp || !new_ten)))) {
    m->interlock_hold = 1u;
    cancel_step(m);
  }
  if (st->transport == LINK_TRANSPORT_STOP) {
    m->link_hold = 0u;
    m->interlock_hold = 0u;
  }
  m->panel_flags = st->flags;
  m->tension_req = (st->flags & LINK_PANEL_TENSION) ? 1u : 0u;
  m->lamp = (st->flags & LINK_PANEL_PREVIEW_LAMP) ? 1u : 0u;
  m->framing = st->framing;
  m->exposure = st->exposure;
  m->fps_set = fps_ok(st->fps_set) ? st->fps_set : (uint8_t)LINK_FPS_DEFAULT;
  if (st->transport < LINK_TRANSPORT_COUNT) {
    m->panel_transport = st->transport;
  } else {
    m->panel_transport = LINK_TRANSPORT_STOP;
  }
}

static void apply_step(panel_motor_t *m, uint8_t seq, int8_t frames)
{
  int mag;

  if (m->have_step_seq && seq == m->last_step_seq &&
      (m->time_ms - m->last_step_ms) < MOTOR_SEQ_DUP_MS) {
    return;
  }
  m->have_step_seq = 1u;
  m->last_step_seq = seq;
  m->last_step_ms = m->time_ms;

  mag = (int)frames;
  if (mag < 0) {
    mag = -mag;
  }
  if (frames == 0 || mag > MOTOR_STEP_FRAMES_MAX) {
    return;
  }
  /* Lamp, fault, a dead link, or tension that is not yet taut: the
   * press is dropped, not saved across the wind-up. */
  if ((m->lat1 && m->lat2) || m->lamp || !m->link_alive || !m->tension_taut ||
      m->link_hold || m->interlock_hold) {
    return;
  }

  m->step_pending = 1u;
  m->step_pending_dir = (frames > 0) ? (uint8_t)MOTOR_DIR_FWD : (uint8_t)MOTOR_DIR_REV;
  m->step_pending_pulses = (uint32_t)mag * PULSES_PER_FRAME;
}

static void apply_reset(panel_motor_t *m, uint8_t seq)
{
  if (m->have_reset_seq && seq == m->last_reset_seq &&
      (m->time_ms - m->last_reset_ms) < MOTOR_SEQ_DUP_MS) {
    return;
  }
  m->have_reset_seq = 1u;
  m->last_reset_seq = seq;
  m->last_reset_ms = m->time_ms;
  /* Current film position reads as frame 0. The pulse integrator is left
   * running so the shaft model does not lose a fraction of a pulse. */
  m->frame_origin = m->pulse_pos;
  m->frame = 0;
}

void panel_motor_hw_sync(panel_motor_t *m, int32_t pos, uint32_t step_pulses,
                         uint8_t step_done)
{
  m->use_hw_pulses = 1u;
  m->pulse_pos = pos;
  m->hw_step_pulses = step_pulses;
  if (m->step_active) {
    if (step_pulses >= m->step_goal) {
      m->step_left = 0u;
    } else {
      m->step_left = m->step_goal - step_pulses;
    }
  }
  if (step_done) {
    m->hw_step_done = 1u;
  }
}

void panel_motor_rx_byte(panel_motor_t *m, uint8_t byte)
{
  link_frame_t frame;

  if (!link_parser_byte(&m->parser, byte, &frame)) {
    return;
  }
  if (frame.type == LINK_PANEL_STATE) {
    link_panel_state_t st;
    if (link_decode_panel_state(&frame, &st) == 0) {
      apply_state(m, &st);
    }
  } else if (frame.type == LINK_STEP) {
    uint8_t seq;
    int8_t frames;
    if (link_decode_step(&frame, &seq, &frames) == 0) {
      apply_step(m, seq, frames);
    }
  } else if (frame.type == LINK_COUNTER_RESET) {
    uint8_t seq;
    if (link_decode_counter_reset(&frame, &seq) == 0) {
      apply_reset(m, seq);
    }
  } else if (frame.type == LINK_WIND && frame.len >= 3u) {
    (void)panel_motor_request_wind(m, frame.payload[0], frame.payload[1],
                                   frame.payload[2], 1u);
  }
}

uint8_t panel_motor_request_wind(panel_motor_t *m, uint8_t seq,
                                 uint8_t feed_wind, uint8_t takeup_wind,
                                 uint8_t from_link)
{
  uint8_t reason = LINK_WIND_OK;
  uint8_t accepted = 0u;

  if (feed_wind > LINK_WIND_B || takeup_wind > LINK_WIND_B) {
    reason = LINK_WIND_BAD;
  } else if (shaft_busy(m) || m->step_hz > 0u ||
             m->phase != MOTOR_PHASE_STOPPED) {
    reason = LINK_WIND_MOVING;
    m->wind_refuse = 1u;
  } else {
    m->feed_wind = feed_wind;
    m->takeup_wind = takeup_wind;
    m->wind_refuse = 0u;
    accepted = 1u;
  }

  m->wind_ack_seq = seq;
  m->wind_ack_accepted = accepted;
  m->wind_ack_reason = reason;
  if (from_link) {
    m->wind_ack_due = 1u;
  }
  return accepted;
}

const char *panel_motor_wind_text(const panel_motor_t *m)
{
  static char text[3];

  text[0] = (m->feed_wind == LINK_WIND_B) ? 'B' : 'A';
  text[1] = (m->takeup_wind == LINK_WIND_B) ? 'B' : 'A';
  text[2] = '\0';
  return text;
}

static uint8_t alarm_active(uint8_t raw_high, uint8_t on, uint8_t invert)
{
  if (!on) {
    return 0u;
  }
  if (invert) {
    return raw_high ? 0u : 1u;
  }
  return raw_high ? 1u : 0u;
}

static void refresh_fault(panel_motor_t *m)
{
  m->fault_latched = (m->lat1 || m->lat2) ? 1u : 0u;
  /* Status `alm` is either latched fault, not the raw pin level. */
  m->alarm = m->fault_latched;
}

static void hard_stop(panel_motor_t *m)
{
  m->step_hz = 0u;
  m->pulse_acc = 0u;
  m->phase = MOTOR_PHASE_STOPPED;
  m->setup_left = 0u;
  m->reel1_pulses = 0u;
  m->reel2_pulses = 0u;
  cancel_step(m);
}

static void latch_reels(panel_motor_t *m, uint8_t active1, uint8_t active2)
{
#if REEL_ALARMS_LINKED
  if (active1 || active2) {
    m->lat1 = 1u;
    m->lat2 = 1u;
  }
#else
  if (active1) {
    m->lat1 = 1u;
  }
  if (active2) {
    m->lat2 = 1u;
  }
#endif
  refresh_fault(m);
  /* A STEP is one shared move. If either reel latches, end it so the
   * other reel cannot run past the pulse budget. PLAY may continue on
   * the reel that is not latched. */
  if ((active1 || active2) && (m->step_active || m->step_pending)) {
    cancel_step(m);
  }
  if (m->lat1 && m->lat2) {
    hard_stop(m);
  }
}

void panel_motor_set_alarm_cfg(panel_motor_t *m, uint8_t reel, uint8_t on,
                               uint8_t invert)
{
  if (reel == 1u) {
    m->alm1_on = on ? 1u : 0u;
    m->alm1_invert = invert ? 1u : 0u;
    if (!m->alm1_on) {
      m->lat1 = 0u;
    }
  } else if (reel == 2u) {
    m->alm2_on = on ? 1u : 0u;
    m->alm2_invert = invert ? 1u : 0u;
    if (!m->alm2_on) {
      m->lat2 = 0u;
    }
  }
  refresh_fault(m);
  /* Clearing a latch must not restart a reel at the current speed. */
  if (m->step_hz > 0u || m->step_active || m->step_pending ||
      m->phase != MOTOR_PHASE_STOPPED) {
    m->local_hold = 1u;
    cancel_step(m);
  }
}

const char *panel_motor_alarm_cfg_text(const panel_motor_t *m)
{
  static char text[5];

  text[0] = '1';
  text[1] = !m->alm1_on ? 'X' : (m->alm1_invert ? 'I' : 'N');
  text[2] = '2';
  text[3] = !m->alm2_on ? 'X' : (m->alm2_invert ? 'I' : 'N');
  text[4] = '\0';
  return text;
}

static void update_link(panel_motor_t *m)
{
  if (!m->link_seen) {
    m->link_alive = 0u;
    return;
  }
  if (m->link_age_ms < LINK_LOSS_MS) {
    m->link_age_ms++;
  }
  if (m->link_age_ms >= LINK_LOSS_MS) {
    if (m->link_alive) {
      m->link_hold = 1u;
    }
    m->link_alive = 0u;
  }
}

static void update_tension(panel_motor_t *m)
{
#if !BENCH_SIM_TENSION
  m->tension_taut = (m->link_alive && m->tension_req) ? 1u : 0u;
  m->tension_ms = 0u;
  return;
#else
  if (!m->link_alive || !m->tension_req) {
    m->tension_taut = 0u;
    m->tension_ms = 0u;
    return;
  }
  if (!m->tension_taut) {
    if (m->tension_ms < MOTOR_TENSION_MS) {
      m->tension_ms++;
    }
    if (m->tension_ms >= MOTOR_TENSION_MS) {
      m->tension_taut = 1u;
    }
  }
#endif
}

static uint8_t debounce(panel_motor_t *m, uint8_t button_down)
{
  uint8_t down = button_down ? 1u : 0u;

  if (down == m->debounced_down) {
    m->debounce_ms = 0u;
    return 0u;
  }
  m->debounce_ms++;
  if (m->debounce_ms < MOTOR_BUTTON_DEBOUNCE_MS) {
    return 0u;
  }
  m->debounced_down = down;
  m->debounce_ms = 0u;
  return down;
}

static void on_press(panel_motor_t *m)
{
  uint8_t active1 = alarm_active(m->alarm1, m->alm1_on, m->alm1_invert);
  uint8_t active2 = alarm_active(m->alarm2, m->alm2_on, m->alm2_invert);

  if (m->lat1 || m->lat2) {
#if REEL_ALARMS_LINKED
    if (!active1 && !active2) {
      m->lat1 = 0u;
      m->lat2 = 0u;
      refresh_fault(m);
    }
#else
    /* Clear each reel whose input now reads OK. A reel still in alarm
     * stays latched. */
    if (m->lat1 && !active1) {
      m->lat1 = 0u;
    }
    if (m->lat2 && !active2) {
      m->lat2 = 0u;
    }
    refresh_fault(m);
#endif
  }
  /* B1 always stops a running or requested move, including the reel
   * that is not latched. Clearing a latch must not restart at speed. */
  if (m->phase != MOTOR_PHASE_STOPPED || m->step_hz > 0u ||
      m->step_pending || m->step_active ||
      m->panel_transport == LINK_TRANSPORT_PLAY ||
      m->panel_transport == LINK_TRANSPORT_PLAY_REV ||
      m->panel_transport == LINK_TRANSPORT_FAST_FWD ||
      m->panel_transport == LINK_TRANSPORT_FAST_REV) {
    m->local_hold = 1u;
    cancel_step(m);
  }
  if (m->phase != MOTOR_PHASE_STOPPED || m->step_hz > 0u ||
      m->step_pending || m->step_active) {
    m->local_hold = 1u;
    cancel_step(m);
  }
}

typedef struct {
  uint8_t run;
  motor_dir_t dir;
  uint32_t hz;
  uint8_t transport;
  uint8_t is_step;
} want_t;

static void resolve(panel_motor_t *m, want_t *w)
{
  memset(w, 0, sizeof(*w));
  w->dir = m->dir;
  w->transport = LINK_TRANSPORT_STOP;

  if ((m->lat1 && m->lat2) || m->lamp || !m->link_alive || !m->tension_req ||
      m->local_hold || m->link_hold || m->interlock_hold) {
    cancel_step(m);
  }

  if (!motion_allowed(m)) {
    return;
  }

  /* Queued STEP waits until the shaft is still, then owns the move so a
   * stale PLAY cannot resume under it. The panel sends STOP first. */
  if (m->step_pending && !m->step_active) {
    if (m->phase != MOTOR_PHASE_STOPPED || m->step_hz > 0u) {
      return;
    }
    m->step_active = 1u;
    m->step_dir = m->step_pending_dir;
    m->step_left = m->step_pending_pulses;
    m->step_goal = m->step_pending_pulses;
    m->step_pending = 0u;
  }

  if (m->step_active) {
    if (!m->use_hw_pulses && m->step_left == 0u && m->step_hz == 0u &&
        m->phase == MOTOR_PHASE_STOPPED) {
      m->step_active = 0u;
    } else {
      w->run = 1u;
      w->is_step = 1u;
      w->dir = (motor_dir_t)m->step_dir;
      w->hz = MOTOR_STEP_HZ;
      w->transport = (m->step_dir == (uint8_t)MOTOR_DIR_REV)
                         ? (uint8_t)LINK_TRANSPORT_PLAY_REV
                         : (uint8_t)LINK_TRANSPORT_PLAY;
      return;
    }
  }

  switch (m->panel_transport) {
  case LINK_TRANSPORT_PLAY:
    w->run = 1u;
    w->dir = MOTOR_DIR_FWD;
    w->hz = play_hz(m);
    w->transport = LINK_TRANSPORT_PLAY;
    break;
  case LINK_TRANSPORT_PLAY_REV:
    w->run = 1u;
    w->dir = MOTOR_DIR_REV;
    w->hz = play_hz(m);
    w->transport = LINK_TRANSPORT_PLAY_REV;
    break;
  case LINK_TRANSPORT_FAST_FWD:
    w->run = 1u;
    w->dir = MOTOR_DIR_FWD;
    w->hz = fast_hz(m);
    w->transport = LINK_TRANSPORT_FAST_FWD;
    break;
  case LINK_TRANSPORT_FAST_REV:
    w->run = 1u;
    w->dir = MOTOR_DIR_REV;
    w->hz = fast_hz(m);
    w->transport = LINK_TRANSPORT_FAST_REV;
    break;
  case LINK_TRANSPORT_PAUSE:
    w->transport = LINK_TRANSPORT_PAUSE;
    break;
  default:
    break;
  }
}

/* 1 MHz step clock cannot make a 16-bit period below MOTOR_MIN_STEP_HZ,
 * so the ramp leaves 0 at 16 Hz and drops from 16 Hz straight to 0. */
static uint32_t ramp_step(uint32_t hz, uint32_t target)
{
  if (hz < target) {
    uint32_t next = (hz < MOTOR_MIN_STEP_HZ) ? MOTOR_MIN_STEP_HZ
                                            : hz + MOTOR_ACCEL_HZ_PER_MS;
    return (next > target) ? target : next;
  }
  if (hz > target) {
    uint32_t next;
    if (hz <= MOTOR_MIN_STEP_HZ) {
      return target;
    }
    next = hz - MOTOR_ACCEL_HZ_PER_MS;
    if (next < MOTOR_MIN_STEP_HZ) {
      return (target == 0u) ? 0u : MOTOR_MIN_STEP_HZ;
    }
    return next;
  }
  return hz;
}

static void ramp_toward(panel_motor_t *m, uint32_t target)
{
  m->step_hz = ramp_step(m->step_hz, target);
}

/* Pulses emitted if this millisecond starts decelerating from hz. Mirrors
 * ramp_toward(0) then the accumulator in emit_pulses(). */
static uint32_t pulses_if_decel(uint32_t hz, uint32_t acc)
{
  uint32_t n = 0u;
  uint32_t guard = 0u;

  while (hz > 0u && guard < 20000u) {
    hz = ramp_step(hz, 0u);
    acc += hz;
    n += acc / 1000u;
    acc %= 1000u;
    guard++;
  }
  return n;
}

/* Pulses if this tick ramps toward target and then decelerates to 0.
 * Used so a STEP starts slowing down one tick before the stop distance
 * would be overrun, and still lands on an exact pulse count at 0 Hz. */
static uint32_t pulses_commit(uint32_t hz, uint32_t acc, uint32_t target)
{
  uint32_t n;

  hz = ramp_step(hz, target);
  acc += hz;
  n = acc / 1000u;
  acc %= 1000u;
  return n + pulses_if_decel(hz, acc);
}

static void emit_pulses(panel_motor_t *m)
{
  uint32_t n;

  if (m->step_hz == 0u) {
    return;
  }
  m->pulse_acc += m->step_hz;
  n = m->pulse_acc / 1000u;
  m->pulse_acc %= 1000u;
  if (m->step_active) {
    if (n > m->step_left) {
      n = m->step_left;
      m->pulse_acc = 0u;
    }
    m->step_left -= n;
  }
  if (n == 0u || m->use_hw_pulses) {
    return;
  }
  if (m->dir == MOTOR_DIR_REV) {
    m->pulse_pos -= (int32_t)n;
  } else {
    m->pulse_pos += (int32_t)n;
  }
}

static void finish_stopped(panel_motor_t *m)
{
  m->phase = MOTOR_PHASE_STOPPED;
  m->step_hz = 0u;
  m->pulse_acc = 0u;
  m->setup_left = 0u;
}

static void begin_dir_setup(panel_motor_t *m, motor_dir_t dir, uint8_t transport)
{
  m->dir = dir;
  m->step_hz = 0u;
  m->pulse_acc = 0u;
  m->phase = MOTOR_PHASE_DIR_SETUP;
  m->setup_left = MOTOR_DIR_SETUP_MS;
  m->committed_transport = transport;
}

static void service_motion(panel_motor_t *m)
{
  want_t w;
  uint32_t target;

  /* Hardware already cut the STEP at the pulse budget. Do not ramp
   * with TIM13 running again. */
  if (m->use_hw_pulses && m->hw_step_done) {
    m->hw_step_done = 0u;
    m->step_active = 0u;
    m->step_left = 0u;
    finish_stopped(m);
  }

  resolve(m, &w);

  if (m->phase == MOTOR_PHASE_STOPPED) {
    if (!w.run) {
      m->step_hz = 0u;
      return;
    }
    begin_dir_setup(m, w.dir, w.transport);
    return;
  }

  if (m->phase == MOTOR_PHASE_DIR_SETUP) {
    if (!w.run) {
      finish_stopped(m);
      return;
    }
    if (w.dir != m->dir) {
      begin_dir_setup(m, w.dir, w.transport);
      return;
    }
    m->committed_transport = w.transport;
    m->step_hz = 0u;
    if (m->setup_left > 0u) {
      m->setup_left--;
    }
    if (m->setup_left > 0u) {
      return;
    }
    m->phase = MOTOR_PHASE_MOVING;
  }

  if (!w.run || w.dir != m->dir) {
    if (m->step_hz == 0u) {
      finish_stopped(m);
      if (w.run) {
        begin_dir_setup(m, w.dir, w.transport);
      }
      return;
    }
    ramp_toward(m, 0u);
    emit_pulses(m);
    if (m->step_hz == 0u) {
      finish_stopped(m);
    }
    return;
  }

  m->committed_transport = w.transport;
  target = w.hz;
  if (w.is_step) {
    if (!m->use_hw_pulses && m->step_left == 0u && m->step_hz == 0u) {
      m->step_active = 0u;
      finish_stopped(m);
      return;
    }
    /* Decel when staying at this speed (or speeding up) would finish past
     * the budget. After the budget is spent, keep slowing to 0 Hz with no
     * further pulses so the stop itself is still a ramp. On the board the
     * hardware budget is the one that finishes the STEP, so stay at least
     * at the 16 Hz floor until that IRQ reports done. */
    if (m->step_left == 0u ||
        pulses_commit(m->step_hz, m->pulse_acc, 0u) >= m->step_left ||
        pulses_commit(m->step_hz, m->pulse_acc, w.hz) > m->step_left) {
      target = 0u;
    }
  }

  ramp_toward(m, target);
  if (m->use_hw_pulses && m->step_active && !m->hw_step_done &&
      m->step_hz < MOTOR_MIN_STEP_HZ) {
    m->step_hz = MOTOR_MIN_STEP_HZ;
  }
  emit_pulses(m);
  if (!m->use_hw_pulses && w.is_step && m->step_left == 0u && m->step_hz == 0u) {
    m->step_active = 0u;
    finish_stopped(m);
  }
}

static void publish(panel_motor_t *m)
{
  uint32_t fps;

  {
    uint8_t moving = (m->step_hz > 0u &&
                      !(m->use_hw_pulses && m->hw_step_done)) ? 1u : 0u;
    m->reel1_pulses = (moving && !m->lat1) ? 1u : 0u;
    m->reel2_pulses = (moving && !m->lat2) ? 1u : 0u;
    m->pulses_enabled = (m->reel1_pulses || m->reel2_pulses) ? 1u : 0u;
  }
  m->dir_asserted = (m->phase != MOTOR_PHASE_STOPPED) ? 1u : 0u;
  {
    int32_t rel = m->pulse_pos - m->frame_origin;
    if (rel >= 0) {
      m->frame = rel / (int32_t)PULSES_PER_FRAME;
    } else {
      m->frame = (rel - ((int32_t)PULSES_PER_FRAME - 1)) / (int32_t)PULSES_PER_FRAME;
    }
  }

  if (m->phase == MOTOR_PHASE_STOPPED && m->step_hz == 0u) {
    m->transport = (m->panel_transport == LINK_TRANSPORT_PAUSE)
                       ? (uint8_t)LINK_TRANSPORT_PAUSE
                       : (uint8_t)LINK_TRANSPORT_STOP;
  } else {
    m->transport = m->committed_transport;
  }

  fps = (m->step_hz * 100u) / PULSES_PER_FRAME;
  if (fps > 65535u) {
    fps = 65535u;
  }
  m->fps_x100 = (uint16_t)fps;

  m->telem_flags = 0u;
  if (m->step_hz > 0u) {
    m->telem_flags |= LINK_FLAG_MOTOR;
  }
  if (m->lamp) {
    m->telem_flags |= LINK_FLAG_PREVIEW;
  }
  if (m->tension_taut) {
    m->telem_flags |= LINK_FLAG_TENSION;
  }

  m->telem_div++;
  if (m->telem_div >= MOTOR_TELEM_PERIOD_MS) {
    m->telem_div = 0u;
    m->telem_due = 1u;
  }
}

void panel_motor_tick(panel_motor_t *m, uint8_t button_down, uint8_t alarm_high)
{
  panel_motor_tick_alarms(m, button_down, alarm_high, 0u);
}

void panel_motor_tick_alarms(panel_motor_t *m, uint8_t button_down,
                             uint8_t alarm1_high, uint8_t alarm2_high)
{
  m->time_ms++;
  m->alarm1 = alarm1_high ? 1u : 0u;
  m->alarm2 = alarm2_high ? 1u : 0u;
  latch_reels(m,
              alarm_active(m->alarm1, m->alm1_on, m->alm1_invert),
              alarm_active(m->alarm2, m->alm2_on, m->alm2_invert));

  update_link(m);
  update_tension(m);

  if (debounce(m, button_down)) {
    on_press(m);
  }
  if (m->panel_transport == LINK_TRANSPORT_STOP ||
      m->panel_transport == LINK_TRANSPORT_PAUSE) {
    m->local_hold = 0u;
  }

  if (m->lat1 && m->lat2) {
    m->step_hz = 0u;
    m->pulses_enabled = 0u;
    m->reel1_pulses = 0u;
    m->reel2_pulses = 0u;
    m->phase = MOTOR_PHASE_STOPPED;
    publish(m);
    return;
  }

  service_motion(m);
  publish(m);
}

uint8_t panel_motor_encode_telemetry(const panel_motor_t *m, uint8_t *dst, uint8_t dst_cap)
{
  uint8_t p[16];
  uint32_t frame_u;

  frame_u = (uint32_t)m->frame;
  p[0] = (uint8_t)LINK_PROTOCOL_VERSION;
  p[1] = m->transport;
  p[2] = (uint8_t)m->telem_flags;
  p[3] = (uint8_t)(m->telem_flags >> 8);
  p[4] = (uint8_t)frame_u;
  p[5] = (uint8_t)(frame_u >> 8);
  p[6] = (uint8_t)(frame_u >> 16);
  p[7] = (uint8_t)(frame_u >> 24);
  p[8] = (uint8_t)m->fps_x100;
  p[9] = (uint8_t)(m->fps_x100 >> 8);
  p[10] = m->panel_rx;
  p[11] = m->feed_wind;
  p[12] = m->takeup_wind;
  p[13] = m->alarm1;
  p[14] = m->alarm2;
  p[15] = m->wind_refuse;
  return link_frame_encode(LINK_TELEMETRY, p, 16u, dst, dst_cap);
}

uint8_t panel_motor_encode_wind_ack(const panel_motor_t *m, uint8_t *dst, uint8_t dst_cap)
{
  uint8_t p[5];

  p[0] = m->wind_ack_seq;
  p[1] = m->wind_ack_accepted;
  p[2] = m->feed_wind;
  p[3] = m->takeup_wind;
  p[4] = m->wind_ack_reason;
  return link_frame_encode(LINK_WIND_ACK, p, 5u, dst, dst_cap);
}
