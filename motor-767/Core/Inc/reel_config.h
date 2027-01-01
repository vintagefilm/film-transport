/* Per-drive DIR calibration for Reel 1 Motor and Reel 2 Motor.
 *
 * GPIO_PIN_SET releases the open-drain DIR- pin (opto off).
 * GPIO_PIN_RESET sinks it (opto on).
 *
 * REELn_DIR_CCW_LEVEL is the DIR level that turns that reel
 * counterclockwise as seen from the front of the machine.
 *
 * Jan 1 2027 bench: both reel motors mounted shaft-facing opposite the
 * reel face via belt, so CCW level inverted; verified by Joanne.
 * Both defaults are GPIO_PIN_RESET. Wind, panel keys, the frame
 * counter, telemetry, and tension sign are unchanged.
 *
 * These levels do not change the frame counter. If both reels run
 * backwards, flip both levels together. Do not correct that with wind.
 * Change these only while pulses are off.
 */
#ifndef REEL_CONFIG_H
#define REEL_CONFIG_H

#include "stm32f7xx_hal.h"

#define REEL1_DIR_CCW_LEVEL  GPIO_PIN_RESET
#define REEL2_DIR_CCW_LEVEL  GPIO_PIN_RESET

#define REEL_WIND_A  0u
#define REEL_WIND_B  1u

/* REEL_ALARMS_LINKED lives in motion/panel_motor.h. Default 0 isolates
 * the reels for bench testing. Set it to 1 before real film runs. */

#endif /* REEL_CONFIG_H */
