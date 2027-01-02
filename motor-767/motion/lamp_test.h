/* Bench lamp-test state. No HAL types: host tests run this file.
 * TIM1 PWM and the pin drive live in Core/Src/lamp_hw.c. */
#ifndef LAMP_TEST_H
#define LAMP_TEST_H

#include <stdint.h>

#define LAMP_TEST_HZ           500u
#define LAMP_TEST_PULSE_US     20u
#define LAMP_TEST_DURATION_MS  2000u
#define LAMP_TEST_PULSES       1000u

#define LAMP_TEST_OK           0
#define LAMP_TEST_BUSY         1
#define LAMP_TEST_MOTORS       2
#define LAMP_TEST_BAD_CHANNEL  3

#define LAMP_STOP_NONE         0u
#define LAMP_STOP_DONE         1u
#define LAMP_STOP_CMD          2u
#define LAMP_STOP_MOTOR        3u
#define LAMP_STOP_ALARM        4u

typedef struct {
  uint8_t active;
  uint8_t channel;
  uint32_t start_ms;
  uint32_t pulses;
  uint8_t report_ready;
  uint8_t report_channel;
  uint32_t report_pulses;
  uint8_t report_reason;
} lamp_test_t;

void lamp_test_init(lamp_test_t *t);
int lamp_test_start(lamp_test_t *t, uint8_t channel, uint32_t now_ms,
                    uint8_t motors_busy);
void lamp_test_stop(lamp_test_t *t, uint8_t reason);
void lamp_test_on_pulse(lamp_test_t *t);
void lamp_test_poll(lamp_test_t *t, uint32_t now_ms, uint8_t motors_busy,
                    uint8_t alarm);
uint8_t lamp_test_active(const lamp_test_t *t);
uint8_t lamp_test_take_report(lamp_test_t *t, uint8_t *channel,
                              uint32_t *pulses, uint8_t *reason);

#endif /* LAMP_TEST_H */
