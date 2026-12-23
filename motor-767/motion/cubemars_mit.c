#include "cubemars_mit.h"

uint16_t cubemars_mit_torque_u12(int32_t torque_mnm)
{
  int32_t x = torque_mnm;

  if (x < CUBEMARS_MIT_T_MIN_MNM) {
    x = CUBEMARS_MIT_T_MIN_MNM;
  } else if (x > CUBEMARS_MIT_T_MAX_MNM) {
    x = CUBEMARS_MIT_T_MAX_MNM;
  }

  /* Integer form of CubeMars float_to_uint for ±10 N·m, 12 bits.
   * The published map can land on 4096 at +T_MAX; keep the field 12-bit. */
  {
    uint32_t raw = (uint32_t)(((x + 10000) * 256) / 1250);
    if (raw > 0xFFFu) {
      raw = 0xFFFu;
    }
    return (uint16_t)raw;
  }
}

void cubemars_mit_pack_special(uint8_t cmd, uint8_t data[8])
{
  data[0] = 0xFFu;
  data[1] = 0xFFu;
  data[2] = 0xFFu;
  data[3] = 0xFFu;
  data[4] = 0xFFu;
  data[5] = 0xFFu;
  data[6] = 0xFFu;
  data[7] = cmd;
}

void cubemars_mit_pack_torque(int32_t torque_mnm, uint8_t data[8])
{
  uint16_t t_ff = cubemars_mit_torque_u12(torque_mnm);

  /* Kp = 0, Kd = 0, p_des = 0 (0x7FFF), v_des = 0 (0x7FF). */
  data[0] = 0x7Fu;
  data[1] = 0xFFu;
  data[2] = 0x7Fu;
  data[3] = 0xF0u;
  data[4] = 0x00u;
  data[5] = 0x00u;
  data[6] = (uint8_t)(0x00u | ((t_ff >> 8) & 0x0Fu));
  data[7] = (uint8_t)(t_ff & 0xFFu);
}

void cubemars_mit_unpack_reply(const uint8_t data[8], cubemars_mit_reply_t *out)
{
  out->err = (uint8_t)(data[0] >> 4);
  out->motor_id = (uint8_t)(data[0] & 0x0Fu);
  out->pos = (uint16_t)(((uint16_t)data[1] << 8) | data[2]);
  out->vel = (uint16_t)(((uint16_t)data[3] << 4) | (data[4] >> 4));
  out->torque = (uint16_t)((((uint16_t)data[4] & 0x0Fu) << 8) | data[5]);
  out->drive_temp_c = (int8_t)data[6];
  out->motor_temp_c = (int8_t)data[7];
}
