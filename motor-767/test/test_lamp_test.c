#include "lamp_test.h"

#include <stdio.h>

static int failures;

#define CHECK(cond)                                                          \
  do {                                                                       \
    if (!(cond)) {                                                           \
      fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);        \
      failures++;                                                            \
    }                                                                        \
  } while (0)

int main(void)
{
  lamp_test_t t;
  uint8_t channel;
  uint32_t pulses;
  uint8_t reason;
  uint32_t i;

  lamp_test_init(&t);
  CHECK(!lamp_test_active(&t));
  CHECK(lamp_test_start(&t, 0u, 0u, 0u) == LAMP_TEST_BAD_CHANNEL);
  CHECK(lamp_test_start(&t, 5u, 0u, 0u) == LAMP_TEST_BAD_CHANNEL);
  CHECK(!lamp_test_active(&t));

  CHECK(lamp_test_start(&t, 2u, 10u, 1u) == LAMP_TEST_MOTORS);
  CHECK(!lamp_test_active(&t));

  CHECK(lamp_test_start(&t, 2u, 10u, 0u) == LAMP_TEST_OK);
  CHECK(lamp_test_active(&t));
  CHECK(t.channel == 2u);
  CHECK(lamp_test_start(&t, 1u, 11u, 0u) == LAMP_TEST_BUSY);

  for (i = 0u; i < LAMP_TEST_PULSES; i++) {
    lamp_test_on_pulse(&t);
  }
  CHECK(!lamp_test_active(&t));
  CHECK(lamp_test_take_report(&t, &channel, &pulses, &reason));
  CHECK(channel == 2u);
  CHECK(pulses == LAMP_TEST_PULSES);
  CHECK(reason == LAMP_STOP_DONE);

  CHECK(lamp_test_start(&t, 4u, 100u, 0u) == LAMP_TEST_OK);
  lamp_test_poll(&t, 100u + LAMP_TEST_DURATION_MS - 1u, 0u, 0u);
  CHECK(lamp_test_active(&t));
  lamp_test_poll(&t, 100u + LAMP_TEST_DURATION_MS, 0u, 0u);
  CHECK(!lamp_test_active(&t));
  CHECK(lamp_test_take_report(&t, &channel, &pulses, &reason));
  CHECK(reason == LAMP_STOP_DONE);

  CHECK(lamp_test_start(&t, 1u, 0u, 0u) == LAMP_TEST_OK);
  lamp_test_on_pulse(&t);
  lamp_test_poll(&t, 5u, 1u, 0u);
  CHECK(!lamp_test_active(&t));
  CHECK(lamp_test_take_report(&t, &channel, &pulses, &reason));
  CHECK(reason == LAMP_STOP_MOTOR);
  CHECK(pulses == 1u);

  CHECK(lamp_test_start(&t, 3u, 0u, 0u) == LAMP_TEST_OK);
  lamp_test_poll(&t, 1u, 0u, 1u);
  CHECK(!lamp_test_active(&t));
  CHECK(lamp_test_take_report(&t, &channel, &pulses, &reason));
  CHECK(reason == LAMP_STOP_ALARM);

  CHECK(lamp_test_start(&t, 1u, 0u, 0u) == LAMP_TEST_OK);
  lamp_test_stop(&t, LAMP_STOP_CMD);
  CHECK(!lamp_test_active(&t));
  CHECK(lamp_test_take_report(&t, &channel, &pulses, &reason));
  CHECK(reason == LAMP_STOP_CMD);

  if (failures != 0) {
    fprintf(stderr, "%d lamp_test checks failed\n", failures);
    return 1;
  }
  printf("lamp_test: ok\n");
  return 0;
}
