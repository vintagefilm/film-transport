#include "lamp_test.h"

void lamp_test_init(lamp_test_t *t)
{
  if (t == 0) {
    return;
  }
  t->active = 0u;
  t->channel = 0u;
  t->start_ms = 0u;
  t->pulses = 0u;
  t->report_ready = 0u;
  t->report_channel = 0u;
  t->report_pulses = 0u;
  t->report_reason = LAMP_STOP_NONE;
}

int lamp_test_start(lamp_test_t *t, uint8_t channel, uint32_t now_ms,
                    uint8_t motors_busy)
{
  if (t == 0 || channel < 1u || channel > 4u) {
    return LAMP_TEST_BAD_CHANNEL;
  }
  if (t->active) {
    return LAMP_TEST_BUSY;
  }
  if (motors_busy) {
    return LAMP_TEST_MOTORS;
  }
  t->active = 1u;
  t->channel = channel;
  t->start_ms = now_ms;
  t->pulses = 0u;
  return LAMP_TEST_OK;
}

void lamp_test_stop(lamp_test_t *t, uint8_t reason)
{
  if (t == 0 || !t->active) {
    return;
  }
  t->report_ready = 1u;
  t->report_channel = t->channel;
  t->report_pulses = t->pulses;
  t->report_reason = reason;
  t->active = 0u;
  t->channel = 0u;
}

void lamp_test_on_pulse(lamp_test_t *t)
{
  if (t == 0 || !t->active) {
    return;
  }
  if (t->pulses < 0xFFFFFFFFu) {
    t->pulses++;
  }
  if (t->pulses >= LAMP_TEST_PULSES) {
    lamp_test_stop(t, LAMP_STOP_DONE);
  }
}

void lamp_test_poll(lamp_test_t *t, uint32_t now_ms, uint8_t motors_busy,
                    uint8_t alarm)
{
  if (t == 0 || !t->active) {
    return;
  }
  if (alarm) {
    lamp_test_stop(t, LAMP_STOP_ALARM);
    return;
  }
  if (motors_busy) {
    lamp_test_stop(t, LAMP_STOP_MOTOR);
    return;
  }
  if ((uint32_t)(now_ms - t->start_ms) >= LAMP_TEST_DURATION_MS) {
    lamp_test_stop(t, LAMP_STOP_DONE);
  }
}

uint8_t lamp_test_active(const lamp_test_t *t)
{
  return (t != 0 && t->active) ? 1u : 0u;
}

uint8_t lamp_test_take_report(lamp_test_t *t, uint8_t *channel,
                              uint32_t *pulses, uint8_t *reason)
{
  if (t == 0 || !t->report_ready) {
    return 0u;
  }
  if (channel != 0) {
    *channel = t->report_channel;
  }
  if (pulses != 0) {
    *pulses = t->report_pulses;
  }
  if (reason != 0) {
    *reason = t->report_reason;
  }
  t->report_ready = 0u;
  return 1u;
}
