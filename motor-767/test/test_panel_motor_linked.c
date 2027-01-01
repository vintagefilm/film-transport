/* Linked-alarm build: REEL_ALARMS_LINKED=1 stops both reels. */
#include "panel_motor.h"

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
  panel_motor_t m;
  uint32_t i;

  panel_motor_init(&m);
  panel_motor_tick_alarms(&m, 0u, 0u, 1u);
  CHECK(m.lat1 == 1u);
  CHECK(m.lat2 == 1u);
  CHECK(m.fault_latched == 1u);
  CHECK(m.reel1_pulses == 0u);
  CHECK(m.reel2_pulses == 0u);

  for (i = 0; i < MOTOR_BUTTON_DEBOUNCE_MS; i++) {
    panel_motor_tick_alarms(&m, 0u, 0u, 1u);
  }
  for (i = 0; i < MOTOR_BUTTON_DEBOUNCE_MS; i++) {
    panel_motor_tick_alarms(&m, 1u, 0u, 1u);
  }
  CHECK(m.lat1 == 1u);
  CHECK(m.lat2 == 1u);

  for (i = 0; i < MOTOR_BUTTON_DEBOUNCE_MS; i++) {
    panel_motor_tick_alarms(&m, 0u, 0u, 0u);
  }
  for (i = 0; i < MOTOR_BUTTON_DEBOUNCE_MS; i++) {
    panel_motor_tick_alarms(&m, 1u, 0u, 0u);
  }
  CHECK(m.lat1 == 0u);
  CHECK(m.lat2 == 0u);

  if (failures != 0) {
    fprintf(stderr, "%d check(s) failed\n", failures);
    return 1;
  }
  printf("linked alarm host tests passed\n");
  return 0;
}
