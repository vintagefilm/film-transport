#include "cubemars_mit.h"

#include <stdio.h>
#include <string.h>

static int failures;

static void expect_u16(const char *name, uint16_t got, uint16_t want)
{
  if (got != want) {
    fprintf(stderr, "FAIL %s: got 0x%X want 0x%X\n", name, got, want);
    failures++;
  }
}

static void expect_bytes(const char *name, const uint8_t got[8], const uint8_t want[8])
{
  if (memcmp(got, want, 8) != 0) {
    fprintf(stderr, "FAIL %s\n", name);
    failures++;
  }
}

int main(void)
{
  uint8_t data[8];
  cubemars_mit_reply_t reply;
  static const uint8_t zero_tq[8] = {0x7F, 0xFF, 0x7F, 0xF0, 0x00, 0x00, 0x08, 0x00};
  static const uint8_t plus_tq[8] = {0x7F, 0xFF, 0x7F, 0xF0, 0x00, 0x00, 0x08, 0x05};
  static const uint8_t minus_tq[8] = {0x7F, 0xFF, 0x7F, 0xF0, 0x00, 0x00, 0x07, 0xFA};
  static const uint8_t enter[8] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFC};
  static const uint8_t sample_rx[8] = {0x01, 0x80, 0x10, 0x7F, 0xF8, 0x00, 0x21, 0x1E};

  expect_u16("zero torque", cubemars_mit_torque_u12(0), 0x800u);
  expect_u16("+0.03 Nm", cubemars_mit_torque_u12(30), 0x805u);
  expect_u16("-0.03 Nm", cubemars_mit_torque_u12(-30), 0x7FAu);

  cubemars_mit_pack_torque(0, data);
  expect_bytes("pack zero", data, zero_tq);
  cubemars_mit_pack_torque(30, data);
  expect_bytes("pack +0.03", data, plus_tq);
  cubemars_mit_pack_torque(-30, data);
  expect_bytes("pack -0.03", data, minus_tq);

  cubemars_mit_pack_special(CUBEMARS_MIT_ENTER, data);
  expect_bytes("enter", data, enter);

  cubemars_mit_unpack_reply(sample_rx, &reply);
  expect_u16("reply id", reply.motor_id, 0x01u);
  expect_u16("reply err", reply.err, 0x00u);
  expect_u16("reply pos", reply.pos, 0x8010u);
  expect_u16("reply vel", reply.vel, 0x7FFu);
  expect_u16("reply tq", reply.torque, 0x800u);

  if (failures != 0) {
    fprintf(stderr, "%d failures\n", failures);
    return 1;
  }
  puts("test_cubemars_mit ok");
  return 0;
}
