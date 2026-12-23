/* CubeMars GL60 II MIT-mode CAN packing. No HAL types.
 *
 * Torque uses the CubeMars float_to_uint map with T_MIN = -12 N·m and
 * T_MAX = +12 N·m. That range is what makes +0.03 N·m encode as t_ff
 * 0x805 on this bench (SBL-WIR-006). Factory default in the CubeMars
 * manual is ±10 N·m; keep the drive parameter page at ±12 N·m.
 *
 *   t_ff = (int)((t_nm - T_MIN) * (4096 / (T_MAX - T_MIN)))
 *        = (int)((t_mnm + 12000) * 64 / 375)
 *
 * 0.00 N·m -> 0x800, +0.03 N·m -> 0x805, -0.03 N·m -> 0x7FA.
 * Position 0 and velocity 0 use the bench MIT zeros 0x7FFF and 0x7FF,
 * so a zero-torque command is 7F FF 7F F0 00 00 08 00. */
#ifndef CUBEMARS_MIT_H
#define CUBEMARS_MIT_H

#include <stdint.h>

#define CUBEMARS_MIT_T_MIN_MNM     (-12000)
#define CUBEMARS_MIT_T_MAX_MNM     12000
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
