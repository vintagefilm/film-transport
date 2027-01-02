/* FreeRTOS tasks for the NUCLEO-F767ZI film scanner motor board.
 *
 * MotionTask runs the 1 ms transport tick. Console and CAN waits live in
 * ConsoleTask, so a USART3 reply cannot stall STEP/DIR updates.
 *
 * CameraTriggerTask and TensionTask are reserved periodic slots. They do
 * not drive the camera or a dancer yet.
 */
#include "app_freertos.h"
#include "can_bench.h"
#include "cmsis_os.h"
#include "FreeRTOS.h"
#include "task.h"
#include "console.h"
#include "encoder_quad.h"
#include "lamp_hw.h"
#include "main.h"
#include "motor_hw.h"
#include "panel_link.h"
#include "panel_motor.h"

#define MOTION_PERIOD_MS         1u
#define CAMERA_TRIGGER_PERIOD_MS 1u
#define TENSION_PERIOD_MS        5u
#define CONSOLE_PERIOD_MS        1u

static panel_motor_t motor;
static panel_motor_t motor_log;
static volatile uint8_t motor_log_ready;

static void motor_publish_log(void)
{
  taskENTER_CRITICAL();
  motor_log = motor;
  motor_log_ready = 1u;
  taskEXIT_CRITICAL();
}

static uint8_t motors_busy(void)
{
  if (motor.reel1_pulses || motor.reel2_pulses || motor.step_hz > 0u ||
      motor.step_active || motor.transport != LINK_TRANSPORT_STOP ||
      motor.tension_req || can_bench_motion_busy()) {
    return 1u;
  }
  return 0u;
}

static uint8_t lamp_alarm(void)
{
  if (motor.lat1 || motor.lat2 || motor_hw_button_down()) {
    return 1u;
  }
  return 0u;
}

void app_freertos_init(void)
{
  panel_motor_init(&motor);
  /* Boots stopped: TIM13 is not started, PF8 and PF13 are Hi-Z. */
  motor_hw_init();
  lamp_hw_init();
  lamp_hw_bind_busy(motors_busy, lamp_alarm);
  encoder_quad_init();
  console_init();
  console_bind_motor(&motor);
  can_bench_init();
  if (!can_bench_ready()) {
    console_puts("CAN1 not ready\r\n");
  }
  motor_hw_watchdog_init();
  panel_link_start();
  motor_publish_log();
}

void StartMotionTask(void *argument)
{
  uint32_t last_wake;
  uint32_t last_ms;

  (void)argument;
  last_wake = osKernelGetTickCount();
  last_ms = HAL_GetTick();

  for (;;) {
    uint32_t now = HAL_GetTick();
    uint32_t steps = now - last_ms;
    uint8_t telem[24];
    uint8_t telem_n;

    panel_link_poll();
    panel_motor_hw_sync(&motor, motor_hw_pulse_pos(), motor_hw_step_pulses(),
                        motor_hw_step_done());
    panel_link_drain(&motor);
    encoder_quad_poll();
    motor_hw_watchdog_refresh();

    /* Catch up after a late wake, but do not run away if the debugger
     * halted the core. Serial output is not on this path. */
    if (steps > 50u) {
      last_ms = now - 50u;
      steps = 50u;
    }

    while (steps > 0u) {
      last_ms++;
      steps--;
      panel_motor_tick_alarms(&motor, motor_hw_button_down(),
                              motor_hw_alarm1_high(), motor_hw_alarm2_high());
      motor_hw_apply(&motor);
      lamp_hw_poll();
      panel_motor_hw_sync(&motor, motor_hw_pulse_pos(), motor_hw_step_pulses(),
                          motor_hw_step_done());
      encoder_quad_poll();
    }

    motor_hw_heartbeat(now, motor.link_alive);
    motor_publish_log();

    if (motor.telem_due) {
      motor.telem_due = 0u;
      telem_n = panel_motor_encode_telemetry(&motor, telem, (uint8_t)sizeof telem);
      if (telem_n > 0u) {
        panel_link_send(telem, telem_n);
      }
    }
    if (motor.wind_ack_due) {
      uint8_t ack[12];
      uint8_t ack_n;

      motor.wind_ack_due = 0u;
      ack_n = panel_motor_encode_wind_ack(&motor, ack, (uint8_t)sizeof ack);
      if (ack_n > 0u) {
        panel_link_send(ack, ack_n);
      }
    }

    last_wake += MOTION_PERIOD_MS;
    (void)osDelayUntil(last_wake);
  }
}

void StartConsoleTask(void *argument)
{
  uint32_t last_wake;

  (void)argument;
  last_wake = osKernelGetTickCount();

  for (;;) {
    console_poll();
    can_bench_drain();
    if (motor_log_ready) {
      panel_motor_t snap;

      /* MotionTask can overwrite motor_log while this line is printed. */
      taskENTER_CRITICAL();
      snap = motor_log;
      taskEXIT_CRITICAL();
      motor_hw_log(&snap, HAL_GetTick(), panel_link_drops(),
                   panel_link_errors());
    }
    last_wake += CONSOLE_PERIOD_MS;
    (void)osDelayUntil(last_wake);
  }
}

void StartTensionTask(void *argument)
{
  uint32_t last_wake;

  (void)argument;
  last_wake = osKernelGetTickCount();

  /* Reserved for closed-loop tension on the CubeMars GL60 II.
   * Period is 5 ms. This build still uses the simulated taut delay
   * inside panel_motor_tick(). */
  for (;;) {
    last_wake += TENSION_PERIOD_MS;
    (void)osDelayUntil(last_wake);
  }
}

void StartCameraTriggerTask(void *argument)
{
  uint32_t last_wake;

  (void)argument;
  last_wake = osKernelGetTickCount();

  /* Reserved for camera triggering. Period is 1 ms. No trigger pin is
   * assigned in PINOUT.md, and this task does not pulse a camera. */
  for (;;) {
    last_wake += CAMERA_TRIGGER_PERIOD_MS;
    (void)osDelayUntil(last_wake);
  }
}

void StartDefaultTask(void *argument)
{
  (void)argument;
  for (;;) {
    osDelay(100);
  }
}
