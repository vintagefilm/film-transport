/* Per-drive DIR calibration for Reel 1 Motor and Reel 2 Motor.
 *
 * GPIO_PIN_SET releases the open-drain DIR- pin (opto off).
 * GPIO_PIN_RESET sinks it (opto on).
 *
 * REELn_DIR_CCW_LEVEL is the DIR level that turns that reel
 * counterclockwise as seen from the front of the machine.
 *
 * Defaults keep the original Reel 1 behaviour: forward left DIR
 * released. With the default A-wind, forward is counterclockwise, so
 * the default CCW level is SET. Reel 2 uses the same default until
 * it is measured.
 *
 * Measure each reel alone, with no film joining the reels. A wrong
 * level on one reel makes the two reels pull against each other.
 * These levels do not change the frame counter. If both reels run
 * backwards, flip both levels together. Do not correct that with wind.
 *
 * Measure once, with the transport stopped and 40 V on:
 *   1. Jog Reel 1 slowly from the panel or the PC host.
 *   2. Watch the shaft from the front. If it turns clockwise, set
 *      REEL1_DIR_CCW_LEVEL to GPIO_PIN_RESET, rebuild, and flash.
 *   3. Repeat for Reel 2 and REEL2_DIR_CCW_LEVEL.
 * Change these only while pulses are off.
 */
#ifndef REEL_CONFIG_H
#define REEL_CONFIG_H

#include "stm32f7xx_hal.h"

#define REEL1_DIR_CCW_LEVEL  GPIO_PIN_SET
#define REEL2_DIR_CCW_LEVEL  GPIO_PIN_SET

#define REEL_WIND_A  0u
#define REEL_WIND_B  1u

/* REEL_ALARMS_LINKED lives in motion/panel_motor.h. Default 0 isolates
 * the reels for bench testing. Set it to 1 before real film runs. */

#endif /* REEL_CONFIG_H */
