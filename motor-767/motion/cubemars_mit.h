/* CubeMars GL60 II MIT-mode CAN packing. No HAL types.
 *
 * Live flash on Joanne's GL60 II KV28 (read over S-Link):
 *   P_MAX = 12.5 rad, V_MAX = 30.0 rad/s, T_MAX = 10.0 N·m.
 *
 * Torque uses the CubeMars float_to_uint map with T_MIN = -10 N·m and
 * T_MAX = +10 N·m:
 *
 *   t_ff = (int)((t_nm + 10.0) * 4096 / 20.0)
 *        = (int)((t_mnm + 10000) * 256 / 1250)
 *
 * 0.00 N·m -> 0x800, +0.03 N·m -> 0x806, -0.03 N·m -> 0x7F9.
 * Position 0 and velocity 0 use the bench MIT zeros 0x7FFF and 0x7FF,
 * so a zero-torque command is 7F FF 7F F0 00 00 08 00.
 * V_MAX is ±30 rad/s; this bench still commands v_des = 0. */
#ifndef CUBEMARS_MIT_H
#define CUBEMARS_MIT_H

#include <stdint.h>

#define CUBEMARS_MIT_P_MAX_MRAD    12500
#define CUBEMARS_MIT_V_MAX_MRAD_S  30000
#define CUBEMARS_MIT_T_MIN_MNM     (-10000)
#define CUBEMARS_MIT_T_MAX_MNM     10000
#define CUBEMARS_MIT_PULSE_MAX_MNM 150
#define CUBEMARS_MIT_DEFAULT_ID    0x01u

#define CUBEMARS_MIT_ENTER         0xFCu
#define CUBEMARS_MIT_EXIT          0xFDu
#define CUBEMARS_MIT_ZERO          0xFEu

typedef struct {
  uint8_t motor_id;
  uint8_t err;
  uint16_t pos;
  uint16_t vel;
  uint16_t torque;
  int8_t drive_temp_c;
  int8_t motor_temp_c;
} cubemars_mit_reply_t;

uint16_t cubemars_mit_torque_u12(int32_t torque_mnm);
void cubemars_mit_pack_special(uint8_t cmd, uint8_t data[8]);
void cubemars_mit_pack_torque(int32_t torque_mnm, uint8_t data[8]);
void cubemars_mit_unpack_reply(const uint8_t data[8], cubemars_mit_reply_t *out);

#endif /* CUBEMARS_MIT_H */
