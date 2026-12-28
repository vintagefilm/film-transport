#include "app_loop.h"
#include "encoder_quad.h"
#include "main.h"
#include "motor_hw.h"
#include "panel_link.h"

static panel_motor_t *loop_motor;
static uint32_t loop_last_ms;
static uint8_t loop_busy;

void app_loop_bind(panel_motor_t *motor)
{
  loop_motor = motor;
  loop_last_ms = HAL_GetTick();
  loop_busy = 0u;
}

void app_loop_service(void)
{
  uint32_t now;
  uint32_t steps;

  if (loop_motor == 0 || loop_busy) {
    return;
  }

  loop_busy = 1u;
  now = HAL_GetTick();
  steps = now - loop_last_ms;

  panel_link_poll();
  panel_motor_hw_sync(loop_motor, motor_hw_pulse_pos(), motor_hw_step_pulses(),
                      motor_hw_step_done());
  panel_link_drain(loop_motor);
  encoder_quad_poll();
  motor_hw_watchdog_refresh();

  /* Same catch-up cap as the old main loop. A long console print must
   * not invent more than 50 ms of missed ticks after a stall. */
  if (steps > 50u) {
    loop_last_ms = now - 50u;
    steps = 50u;
  }

  while (steps > 0u) {
    loop_last_ms++;
    steps--;
    panel_motor_tick(loop_motor, motor_hw_button_down(), motor_hw_alarm_high());
    motor_hw_apply(loop_motor);
    panel_motor_hw_sync(loop_motor, motor_hw_pulse_pos(), motor_hw_step_pulses(),
                        motor_hw_step_done());
    encoder_quad_poll();
  }

  loop_busy = 0u;
}
