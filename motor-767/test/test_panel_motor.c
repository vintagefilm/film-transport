/* Host tests: link frames, panel-driven motion, telemetry.
 * The motion sources compiled here are the ones the firmware links. */
#include "panel_motor.h"
#include "motor_pwm.h"

#include <stdio.h>
#include <string.h>

static int failures;

#define CHECK(cond)                                                          \
  do {                                                                       \
    if (!(cond)) {                                                           \
      fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);        \
      failures++;                                                            \
    }                                                                        \
  } while (0)

static uint8_t crc8(uint8_t crc, uint8_t byte)
{
  int i;
  crc ^= byte;
  for (i = 0; i < 8; i++) {
    crc = (crc & 0x80u) ? (uint8_t)((crc << 1) ^ 0x07u) : (uint8_t)(crc << 1);
  }
  return crc;
}

static void feed(panel_motor_t *m, const uint8_t *bytes, unsigned n)
{
  unsigned i;
  for (i = 0; i < n; i++) {
    panel_motor_rx_byte(m, bytes[i]);
  }
}

static uint8_t encode_state(uint8_t *dst, uint8_t cap, uint8_t transport,
                            int16_t framing, uint16_t exposure, uint8_t flags,
                            uint8_t fps)
{
  uint8_t p[8];
  uint16_t fr = (uint16_t)framing;
  p[0] = (uint8_t)LINK_PROTOCOL_VERSION;
  p[1] = transport;
  p[2] = (uint8_t)fr;
  p[3] = (uint8_t)(fr >> 8);
  p[4] = (uint8_t)exposure;
  p[5] = (uint8_t)(exposure >> 8);
  p[6] = flags;
  p[7] = fps;
  return link_frame_encode(LINK_PANEL_STATE, p, 8u, dst, cap);
}

static void send_state(panel_motor_t *m, uint8_t transport, int16_t framing,
                       uint16_t exposure, uint8_t flags, uint8_t fps)
{
  uint8_t frame[24];
  uint8_t n = encode_state(frame, (uint8_t)sizeof frame, transport, framing,
                           exposure, flags, fps);
  CHECK(n == 12u);
  feed(m, frame, n);
}

static void send_step(panel_motor_t *m, uint8_t seq, int8_t frames)
{
  uint8_t p[2];
  uint8_t frame[8];
  uint8_t n;
  p[0] = seq;
  p[1] = (uint8_t)frames;
  n = link_frame_encode(LINK_STEP, p, 2u, frame, (uint8_t)sizeof frame);
  CHECK(n == 6u);
  feed(m, frame, n);
}

/* Panel state on every tick, so a long ramp does not look like link loss. */
static void tick_live(panel_motor_t *m, uint8_t transport, uint8_t flags, uint8_t fps)
{
  send_state(m, transport, 0, 500u, flags, fps);
  panel_motor_tick(m, 0u, 0u);
}

static void make_taut(panel_motor_t *m)
{
  uint32_t i;
  for (i = 0; i < MOTOR_TENSION_MS; i++) {
    if ((i % 200u) == 0u) {
      send_state(m, LINK_TRANSPORT_STOP, 0, 500u, LINK_PANEL_TENSION, 24u);
    }
    panel_motor_tick(m, 0u, 0u);
    if (i + 1u < MOTOR_TENSION_MS) {
      CHECK(m->tension_taut == 0u);
    }
  }
  CHECK(m->tension_taut == 1u);
  CHECK(m->link_alive == 1u);
  CHECK(m->step_hz == 0u);
  CHECK(m->pulses_enabled == 0u);
}

static int stopped_idle(const panel_motor_t *m)
{
  return m->phase == MOTOR_PHASE_STOPPED && m->step_hz == 0u &&
         !m->step_active && !m->step_pending;
}

static void test_crc_and_parser(void)
{
  link_parser_t parser;
  link_frame_t frame;
  uint8_t payload[8] = {1u, 2u, 0x2cu, 0x01u, 0xf4u, 0x01u, 0x01u, 24u};
  uint8_t good[16];
  uint8_t bad[16];
  uint8_t extra[32];
  uint8_t n;
  uint8_t crc;
  unsigned i;
  int got;

  CHECK(link_crc8(0u, 0x10u) == 0x70u);
  CHECK(crc8(0u, 0x10u) == 0x70u);

  n = link_frame_encode(LINK_PANEL_STATE, payload, 8u, good, (uint8_t)sizeof good);
  CHECK(n == 12u);
  CHECK(good[0] == 0xa5u);
  CHECK(good[11] == 0x26u);
  crc = 0u;
  for (i = 1; i < 11u; i++) {
    crc = link_crc8(crc, good[i]);
  }
  CHECK(crc == good[11]);

  link_parser_init(&parser);
  got = 0;
  for (i = 0; i < n; i++) {
    int r = link_parser_byte(&parser, good[i], &frame);
    if (i + 1u < n) {
      CHECK(r == 0);
    }
    got = r;
  }
  CHECK(got == 1);
  CHECK(frame.type == LINK_PANEL_STATE);
  CHECK(frame.len == 8u);
  CHECK(memcmp(frame.payload, payload, 8u) == 0);

  /* Three-byte chunks, including a short first chunk. */
  link_parser_init(&parser);
  got = 0;
  for (i = 0; i < n;) {
    unsigned c;
    for (c = 0; c < 3u && i < n; c++, i++) {
      got += link_parser_byte(&parser, good[i], &frame);
    }
  }
  CHECK(got == 1);
  CHECK(frame.payload[7] == 24u);

  memcpy(bad, good, n);
  bad[n - 1u] ^= 0xffu;
  link_parser_init(&parser);
  CHECK(link_parser_byte(&parser, 0x00u, &frame) == 0);
  CHECK(link_parser_byte(&parser, 0xffu, &frame) == 0);
  CHECK(link_parser_byte(&parser, 0x13u, &frame) == 0);
  got = 0;
  for (i = 0; i < n; i++) {
    got += link_parser_byte(&parser, bad[i], &frame);
  }
  CHECK(got == 0);
  /* Illegal length, then a good frame still locks. */
  CHECK(link_parser_byte(&parser, 0xa5u, &frame) == 0);
  CHECK(link_parser_byte(&parser, 0x10u, &frame) == 0);
  CHECK(link_parser_byte(&parser, 40u, &frame) == 0);
  got = 0;
  for (i = 0; i < n; i++) {
    got += link_parser_byte(&parser, good[i], &frame);
  }
  CHECK(got == 1);
  CHECK(frame.type == LINK_PANEL_STATE);

  extra[0] = 0x7fu;
  n = link_frame_encode(0x7fu, extra, 1u, bad, (uint8_t)sizeof bad);
  link_parser_init(&parser);
  got = 0;
  for (i = 0; i < n; i++) {
    got += link_parser_byte(&parser, bad[i], &frame);
  }
  CHECK(got == 1);
  CHECK(frame.type == 0x7fu);
  CHECK(frame.len == 1u);

  {
    uint8_t long_payload[10];
    link_panel_state_t st;
    memcpy(long_payload, payload, 8u);
    long_payload[8] = 0xabu;
    long_payload[9] = 0xcdu;
    n = link_frame_encode(LINK_PANEL_STATE, long_payload, 10u, extra, (uint8_t)sizeof extra);
    CHECK(n == 14u);
    got = 0;
    for (i = 0; i < n; i++) {
      got += link_parser_byte(&parser, extra[i], &frame);
    }
    CHECK(got == 1);
    CHECK(frame.len == 10u);
    CHECK(link_decode_panel_state(&frame, &st) == 0);
    CHECK(st.transport == LINK_TRANSPORT_PLAY);
    CHECK(st.framing == 300);
    CHECK(st.exposure == 500u);
    CHECK(st.flags == LINK_PANEL_TENSION);
    CHECK(st.fps_set == 24u);

    /* Trailing junk, then another good 8-byte frame. */
    CHECK(link_parser_byte(&parser, 0x00u, &frame) == 0);
    CHECK(link_parser_byte(&parser, 0x11u, &frame) == 0);
    CHECK(link_parser_byte(&parser, 0x22u, &frame) == 0);
    got = 0;
    for (i = 0; i < 12u; i++) {
      got += link_parser_byte(&parser, good[i], &frame);
    }
    CHECK(got == 1);
    CHECK(frame.len == 8u);
  }
}

static void test_boot_stays_stopped(void)
{
  panel_motor_t m;
  uint32_t i;

  panel_motor_init(&m);
  CHECK(m.link_hold == 1u);
  m.pulse_pos = -100;
  panel_motor_tick(&m, 0u, 0u);
  CHECK(m.frame == -1);
  m.pulse_pos = -250;
  panel_motor_tick(&m, 0u, 0u);
  CHECK(m.frame == -1);
  m.pulse_pos = -251;
  panel_motor_tick(&m, 0u, 0u);
  CHECK(m.frame == -2);
  m.pulse_pos = 249;
  panel_motor_tick(&m, 0u, 0u);
  CHECK(m.frame == 0);
  m.pulse_pos = 250;
  panel_motor_tick(&m, 0u, 0u);
  CHECK(m.frame == 1);
  panel_motor_init(&m);
  CHECK(m.phase == MOTOR_PHASE_STOPPED);
  CHECK(m.step_hz == 0u);
  CHECK(m.pulses_enabled == 0u);
  CHECK(m.dir_asserted == 0u);
  CHECK(m.fault_latched == 0u);
  CHECK(m.link_alive == 0u);
  CHECK(m.frame == 0);
  CHECK(m.fps_set == LINK_FPS_DEFAULT);

  panel_motor_tick(&m, 0u, 0u);
  CHECK(m.phase == MOTOR_PHASE_STOPPED);
  CHECK(m.pulses_enabled == 0u);

  for (i = 0; i < MOTOR_BUTTON_DEBOUNCE_MS + 50u; i++) {
    panel_motor_tick(&m, 1u, 0u);
    CHECK(m.phase == MOTOR_PHASE_STOPPED);
    CHECK(m.step_hz == 0u);
    CHECK(m.pulses_enabled == 0u);
  }
}

static void test_panel_state_and_speeds(void)
{
  panel_motor_t m;
  uint32_t i;
  uint32_t prev;

  panel_motor_init(&m);
  /* Chunked RX: one byte at a time, including an unknown transport and
   * out-of-range framing, exposure and fps. */
  {
    uint8_t frame[24];
    uint8_t n = encode_state(frame, (uint8_t)sizeof frame, 9u, -600, 5000u,
                             LINK_PANEL_TENSION, 99u);
    CHECK(n > 1u);
    for (i = 0; i + 1u < n; i++) {
      uint8_t one = frame[i];
      feed(&m, &one, 1u);
      CHECK(m.link_alive == 0u);
    }
    feed(&m, &frame[n - 1u], 1u);
  }
  CHECK(m.link_alive == 1u);
  CHECK(m.panel_transport == LINK_TRANSPORT_STOP);
  CHECK(m.framing == -500);
  CHECK(m.exposure == 1000u);
  CHECK(m.fps_set == 24u);
  CHECK(m.tension_req == 1u);
  CHECK(m.tension_taut == 0u);

  make_taut(&m);
  prev = 0u;
  for (i = 0; i < 1500u && m.step_hz != 6000u; i++) {
    uint32_t delta;
    tick_live(&m, LINK_TRANSPORT_PLAY, LINK_PANEL_TENSION, 24u);
    delta = (m.step_hz > prev) ? (m.step_hz - prev) : (prev - m.step_hz);
    CHECK(delta <= MOTOR_MIN_STEP_HZ);
    CHECK(m.step_hz >= prev);
    CHECK(m.dir == MOTOR_DIR_FWD);
    if (m.step_hz > 0u) {
      CHECK(m.pulses_enabled == 1u);
      CHECK((m.telem_flags & LINK_FLAG_MOTOR) != 0u);
    } else {
      CHECK(m.pulses_enabled == 0u);
    }
    prev = m.step_hz;
  }
  CHECK(m.step_hz == 6000u);
  CHECK(m.transport == LINK_TRANSPORT_PLAY);
  CHECK(m.fps_x100 == 2400u);
  CHECK(motor_hz_to_rpm_x100(6000u, MOTOR_PULSES_PER_REV) == 9000u);
  CHECK(motor_hz_to_rpm_x100(1500u, MOTOR_PULSES_PER_REV) == 2250u);
  CHECK(motor_hz_to_rpm_x100(2000u, MOTOR_PULSES_PER_REV) == 3000u);

  prev = m.step_hz;
  for (i = 0; i < 2000u && m.step_hz != 1500u; i++) {
    tick_live(&m, LINK_TRANSPORT_PLAY, LINK_PANEL_TENSION, 6u);
    CHECK(m.dir == MOTOR_DIR_FWD);
    CHECK(m.phase != MOTOR_PHASE_STOPPED);
    CHECK(prev - m.step_hz <= MOTOR_MIN_STEP_HZ || m.step_hz >= prev);
    prev = m.step_hz;
  }
  CHECK(m.step_hz == 1500u);
  CHECK(m.fps_x100 == 600u);
  CHECK(m.fps_set == 6u);

  for (i = 0; i < 6000u && m.step_hz != MOTOR_MAX_STEP_HZ; i++) {
    tick_live(&m, LINK_TRANSPORT_FAST_FWD, LINK_PANEL_TENSION, 24u);
    CHECK(m.step_hz <= MOTOR_MAX_STEP_HZ);
    CHECK(m.dir == MOTOR_DIR_FWD);
  }
  CHECK(m.step_hz == MOTOR_MAX_STEP_HZ);
  CHECK(m.transport == LINK_TRANSPORT_FAST_FWD);
  CHECK(m.fps_x100 == (uint16_t)((MOTOR_MAX_STEP_HZ * 100u) / PULSES_PER_FRAME));
  tick_live(&m, LINK_TRANSPORT_FAST_FWD, LINK_PANEL_TENSION, 24u);
  CHECK(m.step_hz == MOTOR_MAX_STEP_HZ);

  for (i = 0; i < 5000u && m.step_hz != 18000u; i++) {
    tick_live(&m, LINK_TRANSPORT_FAST_FWD, LINK_PANEL_TENSION, 18u);
  }
  CHECK(m.fps_set == 18u);
  CHECK(m.step_hz == 18000u);
}

static void test_direction_reversal(void)
{
  panel_motor_t m;
  uint32_t i;
  uint32_t prev_hz;
  motor_dir_t prev_dir;
  uint8_t prev_pulses;
  int saw_zero;
  int climbed;

  panel_motor_init(&m);
  make_taut(&m);
  for (i = 0; i < 200u; i++) {
    tick_live(&m, LINK_TRANSPORT_PLAY, LINK_PANEL_TENSION, 24u);
  }
  CHECK(m.dir == MOTOR_DIR_FWD);
  CHECK(m.step_hz >= 1000u);
  CHECK(m.pulses_enabled == 1u);

  prev_hz = m.step_hz;
  prev_dir = m.dir;
  prev_pulses = m.pulses_enabled;
  saw_zero = 0;
  climbed = 0;
  for (i = 0; i < 4000u; i++) {
    uint32_t delta;
    tick_live(&m, LINK_TRANSPORT_PLAY_REV, LINK_PANEL_TENSION, 24u);
    if (m.dir != prev_dir) {
      CHECK(prev_pulses == 0u);
      CHECK(m.pulses_enabled == 0u);
      CHECK(m.step_hz == 0u);
      CHECK(saw_zero == 1);
    }
    if (m.pulses_enabled) {
      CHECK(m.step_hz > 0u);
    } else {
      CHECK(m.step_hz == 0u);
    }
    delta = (m.step_hz > prev_hz) ? (m.step_hz - prev_hz) : (prev_hz - m.step_hz);
    CHECK(delta <= MOTOR_MIN_STEP_HZ);

    if (!saw_zero) {
      CHECK(m.dir == MOTOR_DIR_FWD);
      CHECK(m.step_hz <= prev_hz);
      if (m.step_hz == 0u) {
        saw_zero = 1;
      }
    } else if (m.dir == MOTOR_DIR_REV && m.step_hz > prev_hz) {
      climbed = 1;
    }
    prev_hz = m.step_hz;
    prev_dir = m.dir;
    prev_pulses = m.pulses_enabled;
    if (m.dir == MOTOR_DIR_REV && m.step_hz == 6000u) {
      break;
    }
  }
  CHECK(saw_zero == 1);
  CHECK(climbed == 1);
  CHECK(m.dir == MOTOR_DIR_REV);
  CHECK(m.transport == LINK_TRANSPORT_PLAY_REV);
  CHECK(m.step_hz == 6000u);
  CHECK(m.pulses_enabled == 1u);
}

static void test_step_exact_and_dedup(void)
{
  panel_motor_t m;
  int32_t origin;
  uint32_t i;
  int32_t peak;
  uint32_t prev;

  panel_motor_init(&m);
  make_taut(&m);
  origin = m.pulse_pos;
  send_state(&m, LINK_TRANSPORT_STOP, 0, 500u, LINK_PANEL_TENSION, 24u);
  send_step(&m, 1u, 1);
  send_step(&m, 1u, 1);
  peak = 0;
  prev = 0u;
  for (i = 0; i < 20000u; i++) {
    if ((i % 200u) == 0u) {
      send_state(&m, LINK_TRANSPORT_STOP, 0, 500u, LINK_PANEL_TENSION, 24u);
    }
    panel_motor_tick(&m, 0u, 0u);
    if ((int32_t)m.step_hz > peak) {
      peak = (int32_t)m.step_hz;
    }
    if (m.step_hz >= prev) {
      CHECK(m.step_hz - prev <= MOTOR_MIN_STEP_HZ);
    } else {
      CHECK(prev - m.step_hz <= MOTOR_MIN_STEP_HZ);
    }
    prev = m.step_hz;
    if (i > 2u && stopped_idle(&m)) {
      break;
    }
  }
  CHECK(m.pulse_pos - origin == (int32_t)PULSES_PER_FRAME);
  CHECK(m.frame == 1);
  CHECK(m.step_hz == 0u);
  CHECK(m.pulses_enabled == 0u);
  CHECK(m.transport == LINK_TRANSPORT_STOP);
  CHECK(peak > 0);
  CHECK(peak <= (int32_t)MOTOR_STEP_HZ);

  send_step(&m, 2u, 10);
  peak = 0;
  for (i = 0; i < 40000u; i++) {
    if ((i % 200u) == 0u) {
      send_state(&m, LINK_TRANSPORT_STOP, 0, 500u, LINK_PANEL_TENSION, 24u);
    }
    panel_motor_tick(&m, 0u, 0u);
    if ((int32_t)m.step_hz > peak) {
      peak = (int32_t)m.step_hz;
    }
    if (i > 2u && stopped_idle(&m)) {
      break;
    }
  }
  CHECK(m.pulse_pos - origin == (int32_t)(11u * PULSES_PER_FRAME));
  CHECK(m.frame == 11);
  CHECK(peak == (int32_t)MOTOR_STEP_HZ);

  send_step(&m, 3u, 101);
  send_step(&m, 3u, 1);
  for (i = 0; i < 300u; i++) {
    panel_motor_tick(&m, 0u, 0u);
  }
  CHECK(m.frame == 11);

  send_step(&m, 0u, -2);
  for (i = 0; i < 40000u; i++) {
    if ((i % 200u) == 0u) {
      send_state(&m, LINK_TRANSPORT_STOP, 0, 500u, LINK_PANEL_TENSION, 24u);
    }
    panel_motor_tick(&m, 0u, 0u);
    if (i > 2u && stopped_idle(&m)) {
      break;
    }
  }
  CHECK(m.pulse_pos - origin == (int32_t)(9u * PULSES_PER_FRAME));
  CHECK(m.frame == 9);
}

static void test_step_while_moving(void)
{
  panel_motor_t m;
  int32_t at_rest;
  int saw_rest;
  uint32_t i;

  panel_motor_init(&m);
  make_taut(&m);
  for (i = 0; i < 300u; i++) {
    tick_live(&m, LINK_TRANSPORT_PLAY, LINK_PANEL_TENSION, 24u);
  }
  CHECK(m.step_hz > 500u);

  /* STOP and STEP are drained together, the way the panel sends them. */
  send_state(&m, LINK_TRANSPORT_STOP, 0, 500u, LINK_PANEL_TENSION, 24u);
  send_step(&m, 4u, 4);
  at_rest = 0;
  saw_rest = 0;
  for (i = 0; i < 40000u; i++) {
    if ((i % 200u) == 0u) {
      send_state(&m, LINK_TRANSPORT_STOP, 0, 500u, LINK_PANEL_TENSION, 24u);
    }
    panel_motor_tick(&m, 0u, 0u);
    if (!saw_rest && m.phase == MOTOR_PHASE_STOPPED && m.step_hz == 0u && m.step_pending) {
      at_rest = m.pulse_pos;
      saw_rest = 1;
    }
    if (saw_rest && i > 2u && stopped_idle(&m)) {
      break;
    }
  }
  CHECK(saw_rest == 1);
  CHECK(m.step_hz == 0u);
  CHECK(m.transport == LINK_TRANSPORT_STOP);
  CHECK(m.pulse_pos - at_rest == (int32_t)(4u * PULSES_PER_FRAME));
}

static void test_tension_preview_and_link_loss(void)
{
  panel_motor_t m;
  uint32_t i;
  uint32_t prev;
  uint32_t before;
  int32_t pos;
  uint8_t unk_payload[1] = {0x5au};
  uint8_t unk[8];
  uint8_t unk_n;

  panel_motor_init(&m);
  send_state(&m, LINK_TRANSPORT_PLAY, 12, 250u, LINK_PANEL_TENSION, 24u);
  for (i = 0; i < MOTOR_TENSION_MS - 1u; i++) {
    if ((i % 200u) == 0u && i != 0u) {
      send_state(&m, LINK_TRANSPORT_PLAY, 12, 250u, LINK_PANEL_TENSION, 24u);
    }
    panel_motor_tick(&m, 0u, 0u);
    CHECK(m.tension_taut == 0u);
    CHECK(m.step_hz == 0u);
    CHECK((m.telem_flags & LINK_FLAG_TENSION) == 0u);
  }
  send_state(&m, LINK_TRANSPORT_PLAY, 12, 250u, LINK_PANEL_TENSION, 24u);
  panel_motor_tick(&m, 0u, 0u);
  CHECK(m.tension_taut == 1u);
  CHECK((m.telem_flags & LINK_FLAG_TENSION) != 0u);
  send_state(&m, LINK_TRANSPORT_STOP, 12, 250u, LINK_PANEL_TENSION, 24u);
  CHECK(m.framing == 12);
  CHECK(m.exposure == 250u);

  for (i = 0; i < 400u; i++) {
    tick_live(&m, LINK_TRANSPORT_PLAY, LINK_PANEL_TENSION, 24u);
  }
  CHECK(m.step_hz > 1000u);

  prev = m.step_hz;
  for (i = 0; i < 5000u; i++) {
    tick_live(&m, LINK_TRANSPORT_PLAY,
              (uint8_t)(LINK_PANEL_TENSION | LINK_PANEL_PREVIEW_LAMP), 24u);
    CHECK(m.lamp == 1u);
    CHECK((m.telem_flags & LINK_FLAG_PREVIEW) != 0u);
    CHECK((m.telem_flags & LINK_FLAG_LIMIT) == 0u);
    CHECK(m.step_hz <= prev);
    if (prev > m.step_hz) {
      CHECK(prev - m.step_hz <= MOTOR_MIN_STEP_HZ);
    }
    prev = m.step_hz;
    if (m.step_hz == 0u && m.phase == MOTOR_PHASE_STOPPED) {
      break;
    }
  }
  CHECK(m.step_hz == 0u);
  CHECK(m.pulses_enabled == 0u);
  CHECK(m.tension_taut == 1u);

  pos = m.pulse_pos;
  send_step(&m, 9u, 5);
  for (i = 0; i < 400u; i++) {
    tick_live(&m, LINK_TRANSPORT_PLAY,
              (uint8_t)(LINK_PANEL_TENSION | LINK_PANEL_PREVIEW_LAMP), 24u);
    CHECK(m.step_hz == 0u);
    CHECK(m.pulse_pos == pos);
  }

  send_state(&m, LINK_TRANSPORT_PLAY, 0, 500u, 0u, 24u);
  panel_motor_tick(&m, 0u, 0u);
  CHECK(m.tension_taut == 0u);
  CHECK(m.tension_req == 0u);
  CHECK((m.telem_flags & LINK_FLAG_TENSION) == 0u);

  make_taut(&m);
  for (i = 0; i < 300u; i++) {
    tick_live(&m, LINK_TRANSPORT_PLAY, LINK_PANEL_TENSION, 24u);
  }
  CHECK(m.step_hz > 500u);
  send_state(&m, LINK_TRANSPORT_PLAY, 0, 500u, LINK_PANEL_TENSION, 24u);
  for (i = 0; i < LINK_LOSS_MS - 1u; i++) {
    panel_motor_tick(&m, 0u, 0u);
    CHECK(m.link_alive == 1u);
    CHECK(m.tension_taut == 1u);
  }
  before = m.step_hz;
  panel_motor_tick(&m, 0u, 0u);
  CHECK(m.link_alive == 0u);
  CHECK(m.link_hold == 1u);
  CHECK(m.tension_taut == 0u);
  CHECK(m.step_hz < before);
  CHECK(before - m.step_hz <= MOTOR_MIN_STEP_HZ);

  /* The same PLAY request after the link returns must not restart.
   * Only a STOP frame clears the latch; the next PLAY then runs. */
  for (i = 0; i < 1500u; i++) {
    tick_live(&m, LINK_TRANSPORT_PLAY, LINK_PANEL_TENSION, 24u);
  }
  CHECK(m.link_alive == 1u);
  CHECK(m.link_hold == 1u);
  CHECK(m.tension_taut == 1u);
  CHECK(m.step_hz == 0u);
  CHECK(m.phase == MOTOR_PHASE_STOPPED);
  send_step(&m, 4u, 1);
  panel_motor_tick(&m, 0u, 0u);
  CHECK(m.step_pending == 0u);
  CHECK(m.step_hz == 0u);
  tick_live(&m, LINK_TRANSPORT_STOP, LINK_PANEL_TENSION, 24u);
  CHECK(m.link_hold == 0u);
  CHECK(m.step_hz == 0u);
  for (i = 0; i < 20u && m.step_hz == 0u; i++) {
    tick_live(&m, LINK_TRANSPORT_PLAY, LINK_PANEL_TENSION, 24u);
  }
  CHECK(m.step_hz > 0u);
  CHECK(m.link_hold == 0u);

  /* Unknown frames do not refresh the watchdog. */
  panel_motor_init(&m);
  send_state(&m, LINK_TRANSPORT_STOP, 0, 500u, LINK_PANEL_TENSION, 24u);
  unk_n = link_frame_encode(0x55u, unk_payload, 1u, unk, (uint8_t)sizeof unk);
  CHECK(unk_n > 0u);
  for (i = 0; i < LINK_LOSS_MS; i++) {
    feed(&m, unk, unk_n);
    panel_motor_tick(&m, 0u, 0u);
    if (i + 1u < LINK_LOSS_MS) {
      CHECK(m.link_alive == 1u);
    }
  }
  CHECK(m.link_alive == 0u);
  CHECK(m.tension_taut == 0u);
}

static void test_interlock_before_shaft_moves(void)
{
  panel_motor_t m;
  uint32_t i;

  /* PLAY while the lamp is already on: lamp off must not start the film. */
  panel_motor_init(&m);
  make_taut(&m);
  send_state(&m, LINK_TRANSPORT_PLAY, 0, 500u,
             (uint8_t)(LINK_PANEL_TENSION | LINK_PANEL_PREVIEW_LAMP), 24u);
  panel_motor_tick(&m, 0u, 0u);
  CHECK(m.lamp == 1u);
  CHECK(m.step_hz == 0u);
  CHECK(m.interlock_hold == 1u);
  for (i = 0; i < 400u; i++) {
    tick_live(&m, LINK_TRANSPORT_PLAY, LINK_PANEL_TENSION, 24u);
    CHECK(m.step_hz == 0u);
    CHECK(m.phase == MOTOR_PHASE_STOPPED);
  }
  CHECK(m.interlock_hold == 1u);
  tick_live(&m, LINK_TRANSPORT_STOP, LINK_PANEL_TENSION, 24u);
  CHECK(m.interlock_hold == 0u);
  for (i = 0; i < 20u && m.step_hz == 0u; i++) {
    tick_live(&m, LINK_TRANSPORT_PLAY, LINK_PANEL_TENSION, 24u);
  }
  CHECK(m.step_hz > 0u);

  /* PLAY while tension is still winding up: a drop, then tension back
   * on, must not start the film either. */
  panel_motor_init(&m);
  send_state(&m, LINK_TRANSPORT_STOP, 0, 500u, LINK_PANEL_TENSION, 24u);
  panel_motor_tick(&m, 0u, 0u);
  CHECK(m.link_hold == 0u);
  for (i = 0; i < 200u; i++) {
    tick_live(&m, LINK_TRANSPORT_PLAY, LINK_PANEL_TENSION, 24u);
    CHECK(m.tension_taut == 0u);
    CHECK(m.step_hz == 0u);
  }
  send_state(&m, LINK_TRANSPORT_PLAY, 0, 500u, 0u, 24u);
  panel_motor_tick(&m, 0u, 0u);
  CHECK(m.interlock_hold == 1u);
  CHECK(m.tension_req == 0u);
  for (i = 0; i < MOTOR_TENSION_MS + 50u; i++) {
    tick_live(&m, LINK_TRANSPORT_PLAY, LINK_PANEL_TENSION, 24u);
    CHECK(m.step_hz == 0u);
  }
  CHECK(m.tension_taut == 1u);
  CHECK(m.interlock_hold == 1u);
  tick_live(&m, LINK_TRANSPORT_STOP, LINK_PANEL_TENSION, 24u);
  CHECK(m.interlock_hold == 0u);
  for (i = 0; i < 20u && m.step_hz == 0u; i++) {
    tick_live(&m, LINK_TRANSPORT_PLAY, LINK_PANEL_TENSION, 24u);
  }
  CHECK(m.step_hz > 0u);
}

static void test_hw_pulse_sync(void)
{
  panel_motor_t m;
  uint32_t i;

  panel_motor_init(&m);
  make_taut(&m);
  panel_motor_hw_sync(&m, 0, 0u, 0u);
  send_state(&m, LINK_TRANSPORT_STOP, 0, 500u, LINK_PANEL_TENSION, 24u);
  send_step(&m, 7u, 1);
  for (i = 0; i < 4000u; i++) {
    if ((i % 200u) == 0u) {
      send_state(&m, LINK_TRANSPORT_STOP, 0, 500u, LINK_PANEL_TENSION, 24u);
    }
    panel_motor_tick(&m, 0u, 0u);
    panel_motor_hw_sync(&m, 0, 0u, 0u);
    if (m.step_active && m.step_hz > 0u) {
      break;
    }
  }
  CHECK(m.step_active == 1u);
  CHECK(m.pulse_pos == 0);

  /* Software may spend its own account, but the STEP stays open until
   * the hardware budget reports done. */
  for (i = 0; i < 4000u; i++) {
    if ((i % 200u) == 0u) {
      send_state(&m, LINK_TRANSPORT_STOP, 0, 500u, LINK_PANEL_TENSION, 24u);
    }
    panel_motor_tick(&m, 0u, 0u);
    panel_motor_hw_sync(&m, 0, 0u, 0u);
    CHECK(m.step_active == 1u);
    CHECK(m.pulse_pos == 0);
    CHECK(m.step_hz >= MOTOR_MIN_STEP_HZ);
  }

  panel_motor_hw_sync(&m, (int32_t)PULSES_PER_FRAME, PULSES_PER_FRAME, 1u);
  panel_motor_tick(&m, 0u, 0u);
  CHECK(m.step_active == 0u);
  CHECK(m.step_hz == 0u);
  CHECK(m.pulses_enabled == 0u);
  CHECK(m.pulse_pos == (int32_t)PULSES_PER_FRAME);
  CHECK(m.frame == 1);

  panel_motor_hw_sync(&m, -100, 0u, 0u);
  panel_motor_tick(&m, 0u, 0u);
  CHECK(m.frame == -1);
}

static void test_alarm_and_button(void)
{
  panel_motor_t m;
  uint32_t i;
  uint32_t before;

  panel_motor_init(&m);
  panel_motor_tick(&m, 0u, 1u);
  CHECK(m.lat1 == 1u);
  CHECK(m.lat2 == 0u);
  CHECK(m.fault_latched == 1u);
  CHECK(m.alarm1 == 1u);
  CHECK(m.reel1_pulses == 0u);

  for (i = 0; i < MOTOR_BUTTON_DEBOUNCE_MS; i++) {
    panel_motor_tick(&m, 0u, 0u);
  }
  for (i = 0; i < MOTOR_BUTTON_DEBOUNCE_MS; i++) {
    panel_motor_tick(&m, 1u, 0u);
  }
  CHECK(m.lat1 == 0u);
  CHECK(m.fault_latched == 0u);

  make_taut(&m);
  CHECK(m.fault_latched == 0u);
  for (i = 0; i < 250u; i++) {
    tick_live(&m, LINK_TRANSPORT_PLAY, LINK_PANEL_TENSION, 24u);
  }
  CHECK(m.step_hz > 500u);
  before = m.step_hz;

  send_state(&m, LINK_TRANSPORT_PLAY, 0, 500u, LINK_PANEL_TENSION, 24u);
  panel_motor_tick(&m, 0u, 1u);
  CHECK(m.lat1 == 1u);
  CHECK(m.lat2 == 0u);
  CHECK(m.fault_latched == 1u);
  CHECK(m.reel1_pulses == 0u);
  CHECK(m.reel2_pulses == 1u);
  CHECK(m.step_hz > 0u);
  CHECK(before > 0u);

  for (i = 0; i < MOTOR_BUTTON_DEBOUNCE_MS; i++) {
    panel_motor_tick(&m, 1u, 1u);
  }
  CHECK(m.lat1 == 1u);

  for (i = 0; i < MOTOR_BUTTON_DEBOUNCE_MS; i++) {
    panel_motor_tick(&m, 0u, 0u);
  }
  CHECK(m.lat1 == 1u);
  CHECK(m.alarm1 == 0u);

  for (i = 0; i < MOTOR_BUTTON_DEBOUNCE_MS; i++) {
    panel_motor_tick(&m, 1u, 0u);
  }
  CHECK(m.lat1 == 0u);
  CHECK(m.fault_latched == 0u);
  CHECK(m.local_hold == 1u);

  for (i = 0; i < 4000u && m.step_hz > 0u; i++) {
    tick_live(&m, LINK_TRANSPORT_PLAY, LINK_PANEL_TENSION, 24u);
  }
  CHECK(m.step_hz == 0u);
  CHECK(m.reel1_pulses == 0u);
  CHECK(m.reel2_pulses == 0u);

  tick_live(&m, LINK_TRANSPORT_STOP, LINK_PANEL_TENSION, 24u);
  CHECK(m.local_hold == 0u);
  for (i = 0; i < 400u && m.step_hz < 500u; i++) {
    tick_live(&m, LINK_TRANSPORT_PLAY, LINK_PANEL_TENSION, 24u);
  }

  /* B1 while the panel still says PLAY ramps to a stop and holds. */
  for (i = 0; i < 400u && m.step_hz < 500u; i++) {
    tick_live(&m, LINK_TRANSPORT_PLAY, LINK_PANEL_TENSION, 24u);
  }
  CHECK(m.step_hz >= 500u);
  for (i = 0; i < MOTOR_BUTTON_DEBOUNCE_MS; i++) {
    panel_motor_tick(&m, 0u, 0u);
  }
  for (i = 0; i < MOTOR_BUTTON_DEBOUNCE_MS; i++) {
    send_state(&m, LINK_TRANSPORT_PLAY, 0, 500u, LINK_PANEL_TENSION, 24u);
    panel_motor_tick(&m, 1u, 0u);
  }
  CHECK(m.local_hold == 1u);
  for (i = 0; i < 4000u && m.step_hz > 0u; i++) {
    uint32_t prev_hz = m.step_hz;
    tick_live(&m, LINK_TRANSPORT_PLAY, LINK_PANEL_TENSION, 24u);
    CHECK(m.step_hz <= prev_hz);
  }
  CHECK(m.step_hz == 0u);
  for (i = 0; i < 100u; i++) {
    tick_live(&m, LINK_TRANSPORT_PLAY, LINK_PANEL_TENSION, 24u);
    CHECK(m.step_hz == 0u);
  }
}

static void test_telemetry(void)
{
  panel_motor_t m;
  uint8_t frame[24];
  uint8_t n;
  uint8_t crc;
  unsigned i;
  panel_motor_init(&m);
  m.transport = LINK_TRANSPORT_PLAY;
  m.telem_flags = LINK_FLAG_MOTOR;
  m.frame = 10;
  m.fps_x100 = 2400u;
  m.panel_rx = 7u;
  n = panel_motor_encode_telemetry(&m, frame, (uint8_t)sizeof frame);
  CHECK(n == 20u);
  CHECK(frame[0] == LINK_SOF);
  CHECK(frame[1] == LINK_TELEMETRY);
  CHECK(frame[2] == 16u);
  CHECK(frame[3] == 1u);
  CHECK(frame[4] == LINK_TRANSPORT_PLAY);
  CHECK(frame[13] == 7u);
  CHECK(frame[14] == LINK_WIND_A);
  CHECK(frame[15] == LINK_WIND_A);
  crc = 0u;
  for (i = 1; i < n - 1u; i++) {
    crc = crc8(crc, frame[i]);
  }
  CHECK(crc == frame[n - 1u]);

  make_taut(&m);
  send_state(&m, LINK_TRANSPORT_STOP, 40, 10u, LINK_PANEL_TENSION, 24u);
  send_step(&m, 1u, -1);
  for (i = 0; i < 20000u; i++) {
    if ((i % 200u) == 0u) {
      send_state(&m, LINK_TRANSPORT_STOP, 40, 10u, LINK_PANEL_TENSION, 24u);
    }
    panel_motor_tick(&m, 0u, 0u);
    if (i > 2u && stopped_idle(&m)) {
      break;
    }
  }
  CHECK(m.frame == -1);
  CHECK(m.pulse_pos == -(int32_t)PULSES_PER_FRAME);
  n = panel_motor_encode_telemetry(&m, frame, (uint8_t)sizeof frame);
  CHECK(n == 20u);
  CHECK(frame[0] == LINK_SOF);
  CHECK(frame[1] == LINK_TELEMETRY);
  CHECK(frame[2] == 16u);
  CHECK(frame[3] == (uint8_t)LINK_PROTOCOL_VERSION);
  CHECK(frame[4] == LINK_TRANSPORT_STOP);
  CHECK(frame[5] == (uint8_t)LINK_FLAG_TENSION);
  CHECK(frame[6] == 0u);
  CHECK(frame[7] == 0xffu && frame[8] == 0xffu && frame[9] == 0xffu && frame[10] == 0xffu);
  CHECK(frame[11] == 0u && frame[12] == 0u);
  CHECK(frame[13] == m.panel_rx);
  crc = 0u;
  for (i = 1; i < n - 1u; i++) {
    crc = link_crc8(crc, frame[i]);
  }
  CHECK(crc == frame[n - 1u]);
  CHECK((m.telem_flags & LINK_FLAG_LIMIT) == 0u);
  CHECK(m.framing == 40);
}

static void send_reset(panel_motor_t *m, uint8_t seq)
{
  uint8_t payload[1];
  uint8_t frame[8];
  uint8_t n;
  payload[0] = seq;
  n = link_frame_encode(LINK_COUNTER_RESET, payload, 1u, frame, (uint8_t)sizeof frame);
  CHECK(n == 5u);
  feed(m, frame, n);
}

static void test_counter_reset(void)
{
  panel_motor_t m;
  link_frame_t decoded;
  uint8_t seq;
  uint8_t short_body[2];
  uint8_t short_frame[8];
  uint8_t n;
  unsigned i;
  uint32_t hz_at_reset;
  uint32_t step_left_at_reset;
  motor_phase_t phase_at_reset;
  int32_t frame_after;

  memset(&decoded, 0, sizeof decoded);
  decoded.type = LINK_COUNTER_RESET;
  decoded.len = 0u;
  CHECK(link_decode_counter_reset(&decoded, &seq) != 0);
  CHECK(link_decode_counter_reset(0, &seq) != 0);
  decoded.type = LINK_STEP;
  decoded.len = 1u;
  decoded.payload[0] = 4u;
  CHECK(link_decode_counter_reset(&decoded, &seq) != 0);
  decoded.type = LINK_COUNTER_RESET;
  decoded.len = 1u;
  decoded.payload[0] = 4u;
  CHECK(link_decode_counter_reset(&decoded, &seq) == 0);
  CHECK(seq == 4u);

  panel_motor_init(&m);
  make_taut(&m);
  send_state(&m, LINK_TRANSPORT_STOP, 0, 500u, LINK_PANEL_TENSION, 24u);
  send_step(&m, 1u, -1);
  for (i = 0; i < 20000u; i++) {
    if ((i % 200u) == 0u) {
      send_state(&m, LINK_TRANSPORT_STOP, 0, 500u, LINK_PANEL_TENSION, 24u);
    }
    panel_motor_tick(&m, 0u, 0u);
    if (i > 2u && stopped_idle(&m)) {
      break;
    }
  }
  CHECK(m.frame == -1);
  CHECK(m.pulse_pos == -(int32_t)PULSES_PER_FRAME);
  CHECK(m.phase == MOTOR_PHASE_STOPPED);
  CHECK(m.step_hz == 0u);

  /* A zero-length payload and a bad CRC must not clear the counter. */
  short_body[0] = LINK_COUNTER_RESET;
  short_body[1] = 0u;
  n = link_frame_encode(LINK_COUNTER_RESET, 0, 0u, short_frame, (uint8_t)sizeof short_frame);
  CHECK(n == 4u);
  feed(&m, short_frame, n);
  CHECK(m.frame == -1);
  CHECK(m.pulse_pos == -(int32_t)PULSES_PER_FRAME);
  send_reset(&m, 1u);
  CHECK(m.frame == 0);
  CHECK(m.pulse_pos == -(int32_t)PULSES_PER_FRAME);
  {
    uint8_t bad[8];
    uint8_t bn = link_frame_encode(LINK_COUNTER_RESET, short_body, 1u, bad, (uint8_t)sizeof bad);
    CHECK(bn == 5u);
    bad[bn - 1u] ^= 0xffu;
    feed(&m, bad, bn);
  }
  CHECK(m.frame == 0);
  CHECK(m.pulse_pos == -(int32_t)PULSES_PER_FRAME);

  /* PLAY keeps running. The first copy of a seq zeroes the count; the
   * repeats, after more frames have accumulated, do not. */
  for (i = 0; i < 2500u && (m.frame < 2 || m.step_hz < 6000u); i++) {
    tick_live(&m, LINK_TRANSPORT_PLAY, LINK_PANEL_TENSION, 24u);
  }
  CHECK(m.frame >= 2);
  CHECK(m.step_hz == 6000u);
  CHECK(m.step_hz > 0u);
  CHECK(m.pulses_enabled == 1u);
  hz_at_reset = m.step_hz;
  phase_at_reset = m.phase;
  step_left_at_reset = m.step_left;
  {
    int32_t held = m.pulse_pos;
    send_reset(&m, 7u);
    send_reset(&m, 7u);
    send_reset(&m, 7u);
    CHECK(m.frame == 0);
    CHECK(m.pulse_pos == held);
    CHECK(m.step_hz == hz_at_reset);
    CHECK(m.phase == phase_at_reset);
    CHECK(m.step_left == step_left_at_reset);
    CHECK(m.pulses_enabled == 1u);
  }

  for (i = 0; i < 50u; i++) {
    tick_live(&m, LINK_TRANSPORT_PLAY, LINK_PANEL_TENSION, 24u);
  }
  CHECK(m.frame >= 1);
  CHECK(m.step_hz > 0u);
  frame_after = m.frame;
  send_reset(&m, 7u);
  send_reset(&m, 7u);
  CHECK(m.frame == frame_after);
  CHECK(m.step_hz > 0u);
  CHECK(m.phase == MOTOR_PHASE_MOVING);

  for (i = 0; i < MOTOR_SEQ_DUP_MS; i++) {
    tick_live(&m, LINK_TRANSPORT_PLAY, LINK_PANEL_TENSION, 24u);
  }
  CHECK(m.frame > frame_after);
  hz_at_reset = m.step_hz;
  send_reset(&m, 7u);
  CHECK(m.frame == 0);
  CHECK(m.step_hz == hz_at_reset);
  CHECK(m.pulses_enabled == 1u);

  /* A STEP already in progress keeps its remaining pulses. */
  send_state(&m, LINK_TRANSPORT_STOP, 0, 500u, LINK_PANEL_TENSION, 24u);
  for (i = 0; i < 8000u && !(m.phase == MOTOR_PHASE_STOPPED && m.step_hz == 0u); i++) {
    if ((i % 200u) == 0u) {
      send_state(&m, LINK_TRANSPORT_STOP, 0, 500u, LINK_PANEL_TENSION, 24u);
    }
    panel_motor_tick(&m, 0u, 0u);
  }
  send_step(&m, 3u, 10);
  for (i = 0; i < 20000u && !(m.step_active && m.step_hz > 0u && m.pulse_pos != 0); i++) {
    if ((i % 200u) == 0u) {
      send_state(&m, LINK_TRANSPORT_STOP, 0, 500u, LINK_PANEL_TENSION, 24u);
    }
    panel_motor_tick(&m, 0u, 0u);
  }
  CHECK(m.step_active == 1u);
  CHECK(m.step_hz > 0u);
  CHECK(m.step_left > 0u);
  step_left_at_reset = m.step_left;
  hz_at_reset = m.step_hz;
  {
    int32_t held = m.pulse_pos;
    send_reset(&m, 9u);
    CHECK(m.frame == 0);
    CHECK(m.pulse_pos == held);
    CHECK(m.step_left == step_left_at_reset);
  }
  CHECK(m.step_hz == hz_at_reset);
  CHECK(m.step_active == 1u);
}

static void test_panel_rx(void)
{
  panel_motor_t m;
  uint8_t frame[24];
  uint8_t n;
  uint8_t bad[24];
  unsigned i;
  uint8_t before;

  panel_motor_init(&m);
  CHECK(m.panel_rx == 0u);
  CHECK(m.link_hold == 1u);
  {
    uint8_t old[24];
    uint8_t on = encode_state(old, (uint8_t)sizeof old, LINK_TRANSPORT_PLAY, 0, 500u,
                              LINK_PANEL_TENSION, 24u);
    CHECK(on == 12u);
    old[3] = 2u;
    {
      uint8_t crc = 0u;
      unsigned k;
      for (k = 1; k < on - 1u; k++) {
        crc = link_crc8(crc, old[k]);
      }
      old[on - 1u] = crc;
    }
    feed(&m, old, on);
  }
  CHECK(m.panel_rx == 0u);
  CHECK(m.link_alive == 0u);
  send_state(&m, LINK_TRANSPORT_STOP, 0, 500u, 0u, 24u);
  CHECK(m.panel_rx == 1u);
  send_state(&m, LINK_TRANSPORT_PLAY, 1, 500u, LINK_PANEL_TENSION, 24u);
  CHECK(m.panel_rx == 2u);

  before = m.panel_rx;
  send_step(&m, 1u, 1);
  send_reset(&m, 1u);
  CHECK(m.panel_rx == before);

  n = encode_state(bad, (uint8_t)sizeof bad, LINK_TRANSPORT_STOP, 0, 500u, 0u, 24u);
  CHECK(n > 4u);
  bad[n - 1u] ^= 0xffu;
  feed(&m, bad, n);
  CHECK(m.panel_rx == before);

  /* A short PANEL_STATE (length byte 0) is not a good frame. */
  {
    uint8_t empty[8];
    uint8_t en = link_frame_encode(LINK_PANEL_STATE, 0, 0u, empty, (uint8_t)sizeof empty);
    CHECK(en == 4u);
    feed(&m, empty, en);
  }
  CHECK(m.panel_rx == before);

  m.panel_rx = 255u;
  send_state(&m, LINK_TRANSPORT_STOP, 0, 500u, 0u, 24u);
  CHECK(m.panel_rx == 0u);
  send_state(&m, LINK_TRANSPORT_STOP, 0, 500u, 0u, 24u);
  CHECK(m.panel_rx == 1u);

  n = panel_motor_encode_telemetry(&m, frame, (uint8_t)sizeof frame);
  CHECK(n == 20u);
  CHECK(frame[1] == LINK_TELEMETRY);
  CHECK(frame[2] == 16u);
  CHECK(frame[13] == 1u);

  panel_motor_init(&m);
  for (i = 0; i < 256u; i++) {
    send_state(&m, LINK_TRANSPORT_STOP, 0, 500u, 0u, 24u);
    CHECK(m.panel_rx == (uint8_t)(i + 1u));
  }
  CHECK(m.panel_rx == 0u);
  n = panel_motor_encode_telemetry(&m, frame, (uint8_t)sizeof frame);
  CHECK(frame[13] == 0u);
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

  CHECK(motor_pwm_timing(clk, 1500u, 10u, &t) == 0);
  CHECK(t.period_ticks == clk / 1500u);
  CHECK(((uint64_t)t.pulse_ticks * 1000000ull) / clk >= 10u);

  CHECK(motor_pwm_timing(clk, 6000u, 10u, &t) == 0);
  CHECK(t.period_ticks == clk / 6000u);
  pulse_us = ((uint64_t)t.pulse_ticks * 1000000ull) / clk;
  period_us = ((uint64_t)t.period_ticks * 1000000ull) / clk;
  CHECK(pulse_us >= 10u);
  CHECK(period_us >= 166u && period_us <= 167u);

  CHECK(motor_pwm_timing(clk, 24000u, 10u, &t) == 0);
  CHECK(t.period_ticks == clk / 24000u);
  CHECK(((uint64_t)t.pulse_ticks * 1000000ull) / clk >= 10u);
  CHECK(motor_pwm_timing(clk, 80000u, 10u, &t) != 0);
}

static uint32_t pwm_period_us(const motor_pwm_timing_t *t, uint32_t timclk_hz)
{
  return (uint32_t)(((uint64_t)t->period_ticks * 1000000ull) / timclk_hz);
}

static uint32_t pwm_pulse_us(const motor_pwm_timing_t *t, uint32_t timclk_hz)
{
  return (uint32_t)(((uint64_t)t->pulse_ticks * 1000000ull) / timclk_hz);
}

static void test_pwm_1mhz_reel_clocks(void)
{
  motor_pwm_timing_t old_tim1;
  motor_pwm_timing_t reel1;
  motor_pwm_timing_t reel2;
  uint32_t rates[4] = {16u, 1500u, 6000u, 24000u};
  unsigned i;

  /* Reel 1 moved from TIM1 (APB2, 216 MHz) to TIM13 (APB1, 108 MHz).
   * The 1 MHz step tick keeps the commanded Hz and the ~50% pulse. */
  CHECK(MOTOR_TIMCLK_HZ == 108000000u);
  CHECK(MOTOR_TIM1CLK_HZ == 216000000u);

  for (i = 0; i < 4u; i++) {
    uint32_t hz = rates[i];
    CHECK(motor_pwm_1mhz_timing(MOTOR_TIM1CLK_HZ, hz, &old_tim1) == 0);
    CHECK(motor_pwm_1mhz_timing(MOTOR_TIMCLK_HZ, hz, &reel1) == 0);
    CHECK(motor_pwm_1mhz_timing(MOTOR_TIMCLK_HZ, hz, &reel2) == 0);
    CHECK(old_tim1.psc == 215u);
    CHECK(reel1.psc == 107u);
    CHECK(reel2.psc == 107u);
    CHECK(reel1.arr == reel2.arr);
    CHECK(reel1.ccr == reel2.ccr);
    CHECK(reel1.arr == old_tim1.arr);
    CHECK(reel1.ccr == old_tim1.ccr);
    CHECK(pwm_period_us(&reel1, MOTOR_TIMCLK_HZ) ==
          pwm_period_us(&old_tim1, MOTOR_TIM1CLK_HZ));
    CHECK(pwm_pulse_us(&reel1, MOTOR_TIMCLK_HZ) >= 10u);
    CHECK(pwm_pulse_us(&old_tim1, MOTOR_TIM1CLK_HZ) >= 10u);
  }

  CHECK(motor_pwm_1mhz_timing(MOTOR_TIMCLK_HZ, 15u, &reel1) != 0);
  CHECK(motor_pwm_1mhz_timing(MOTOR_TIMCLK_HZ, 0u, &reel1) != 0);
}

static void send_wind(panel_motor_t *m, uint8_t seq, uint8_t feed_wind, uint8_t take)
{
  uint8_t p[3];
  uint8_t frame[8];
  uint8_t n;

  p[0] = seq;
  p[1] = feed_wind;
  p[2] = take;
  n = link_frame_encode(LINK_WIND, p, 3u, frame, (uint8_t)sizeof frame);
  CHECK(n == 7u);
  feed(m, frame, n);
}

static void test_wind_and_second_alarm(void)
{
  panel_motor_t m;
  uint8_t ack[12];
  uint8_t n;
  uint32_t i;

  panel_motor_init(&m);
  CHECK(m.feed_wind == LINK_WIND_A);
  CHECK(m.takeup_wind == LINK_WIND_A);
  CHECK(panel_motor_request_wind(&m, 1u, LINK_WIND_A, LINK_WIND_B, 0u) == 1u);
  CHECK(m.feed_wind == LINK_WIND_A);
  CHECK(m.takeup_wind == LINK_WIND_B);

  make_taut(&m);
  for (i = 0; i < 250u; i++) {
    tick_live(&m, LINK_TRANSPORT_PLAY, LINK_PANEL_TENSION, 24u);
  }
  CHECK(m.step_hz > 0u);
  CHECK(panel_motor_request_wind(&m, 2u, LINK_WIND_B, LINK_WIND_B, 1u) == 0u);
  CHECK(m.feed_wind == LINK_WIND_A);
  CHECK(m.takeup_wind == LINK_WIND_B);
  CHECK(m.wind_refuse == 1u);
  CHECK(m.wind_ack_due == 1u);
  CHECK(m.wind_ack_reason == LINK_WIND_MOVING);
  n = panel_motor_encode_wind_ack(&m, ack, (uint8_t)sizeof ack);
  CHECK(n == 9u);
  CHECK(ack[1] == LINK_WIND_ACK);
  CHECK(ack[4] == 0u);

  panel_motor_init(&m);
  panel_motor_tick_alarms(&m, 0u, 0u, 1u);
  CHECK(m.alarm2 == 1u);
  CHECK(m.lat2 == 1u);
  CHECK(m.lat1 == 0u);
  CHECK(m.fault_latched == 1u);
  CHECK(m.alarm == 1u);
  for (i = 0; i < MOTOR_BUTTON_DEBOUNCE_MS; i++) {
    panel_motor_tick_alarms(&m, 0u, 0u, 1u);
  }
  for (i = 0; i < MOTOR_BUTTON_DEBOUNCE_MS; i++) {
    panel_motor_tick_alarms(&m, 1u, 0u, 1u);
  }
  CHECK(m.lat2 == 1u);
  for (i = 0; i < MOTOR_BUTTON_DEBOUNCE_MS; i++) {
    panel_motor_tick_alarms(&m, 0u, 0u, 0u);
  }
  for (i = 0; i < MOTOR_BUTTON_DEBOUNCE_MS; i++) {
    panel_motor_tick_alarms(&m, 1u, 0u, 0u);
  }
  CHECK(m.lat2 == 0u);
  CHECK(m.fault_latched == 0u);

  panel_motor_init(&m);
  send_wind(&m, 9u, LINK_WIND_B, LINK_WIND_A);
  CHECK(m.feed_wind == LINK_WIND_B);
  CHECK(m.takeup_wind == LINK_WIND_A);
  CHECK(m.wind_ack_accepted == 1u);
}

static void press_b1_alarms(panel_motor_t *m, uint8_t a1, uint8_t a2)
{
  uint32_t i;

  for (i = 0; i < MOTOR_BUTTON_DEBOUNCE_MS; i++) {
    panel_motor_tick_alarms(m, 0u, a1, a2);
  }
  for (i = 0; i < MOTOR_BUTTON_DEBOUNCE_MS; i++) {
    panel_motor_tick_alarms(m, 1u, a1, a2);
  }
}

static void test_independent_alarm_config(void)
{
  panel_motor_t m;
  uint32_t i;

  panel_motor_init(&m);
  CHECK(m.alm1_on == 1u);
  CHECK(m.alm2_on == 1u);
  CHECK(strcmp(panel_motor_alarm_cfg_text(&m), "1N2N") == 0);

  make_taut(&m);
  for (i = 0; i < 250u; i++) {
    tick_live(&m, LINK_TRANSPORT_PLAY, LINK_PANEL_TENSION, 24u);
  }
  CHECK(m.step_hz > 0u);

  /* Reel 2 alarm stops only Reel 2. Reel 1 keeps pulsing. */
  panel_motor_tick_alarms(&m, 0u, 0u, 1u);
  CHECK(m.lat2 == 1u);
  CHECK(m.lat1 == 0u);
  CHECK(m.reel2_pulses == 0u);
  CHECK(m.reel1_pulses == 1u);
  CHECK(m.alarm2 == 1u);

  /* B1 clears Reel 1 only when Reel 1 is OK. Reel 2 stays latched. */
  panel_motor_tick_alarms(&m, 0u, 1u, 1u);
  CHECK(m.lat1 == 1u);
  press_b1_alarms(&m, 0u, 1u);
  CHECK(m.lat1 == 0u);
  CHECK(m.lat2 == 1u);
  CHECK(m.local_hold == 1u);
  for (i = 0; i < 4000u && m.step_hz > 0u; i++) {
    tick_live(&m, LINK_TRANSPORT_PLAY, LINK_PANEL_TENSION, 24u);
  }
  CHECK(m.step_hz == 0u);
  CHECK(m.reel1_pulses == 0u);

  /* Invert: low means alarm. Raw high is OK, raw low latches. */
  panel_motor_init(&m);
  panel_motor_set_alarm_cfg(&m, 2u, 1u, 1u);
  CHECK(strcmp(panel_motor_alarm_cfg_text(&m), "1N2I") == 0);
  panel_motor_tick_alarms(&m, 0u, 0u, 1u);
  CHECK(m.lat2 == 0u);
  CHECK(m.alarm2 == 1u);
  panel_motor_tick_alarms(&m, 0u, 0u, 0u);
  CHECK(m.lat2 == 1u);
  CHECK(m.alarm2 == 0u);

  /* Off ignores the input and clears that reel's latch. */
  panel_motor_set_alarm_cfg(&m, 2u, 0u, 1u);
  CHECK(m.lat2 == 0u);
  CHECK(strcmp(panel_motor_alarm_cfg_text(&m), "1N2X") == 0);
  panel_motor_tick_alarms(&m, 0u, 0u, 0u);
  CHECK(m.lat2 == 0u);
  panel_motor_tick_alarms(&m, 0u, 1u, 0u);
  CHECK(m.lat1 == 1u);
  CHECK(m.lat2 == 0u);
}

static void test_alarm_cancels_step(void)
{
  panel_motor_t m;
  uint32_t i;

  panel_motor_init(&m);
  make_taut(&m);
  send_step(&m, 3u, 1);
  for (i = 0; i < 80u && !m.step_active; i++) {
    tick_live(&m, LINK_TRANSPORT_STOP, LINK_PANEL_TENSION, 24u);
  }
  CHECK(m.step_active == 1u);
  panel_motor_tick_alarms(&m, 0u, 1u, 0u);
  CHECK(m.lat1 == 1u);
  CHECK(m.step_active == 0u);
  CHECK(m.step_pending == 0u);
  CHECK(m.reel2_pulses == 0u);
}

int main(void)
{
  test_crc_and_parser();
  test_boot_stays_stopped();
  test_panel_state_and_speeds();
  test_direction_reversal();
  test_step_exact_and_dedup();
  test_step_while_moving();
  test_tension_preview_and_link_loss();
  test_interlock_before_shaft_moves();
  test_hw_pulse_sync();
  test_alarm_and_button();
  test_telemetry();
  test_counter_reset();
  test_panel_rx();
  test_pwm_timing();
  test_pwm_1mhz_reel_clocks();
  test_wind_and_second_alarm();
  test_independent_alarm_config();
  test_alarm_cancels_step();

  if (failures != 0) {
    fprintf(stderr, "%d check(s) failed\n", failures);
    return 1;
  }
  printf("motor-767 host tests passed\n");
  return 0;
}
