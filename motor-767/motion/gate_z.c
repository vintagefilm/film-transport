#include "gate_z.h"

static int32_t gate_z_abs(int32_t value)
{
  if (value < 0) {
    return -value;
  }
  return value;
}

void gate_z_init(gate_z_t *z)
{
  z->z_count = 0u;
  z->last_z_pos = 0;
  z->prev_z_pos = 0;
  z->counts_per_rev = 0;
  z->have_z = 0u;
}

uint8_t gate_z_on_edge(gate_z_t *z, int32_t pos)
{
  if (z->have_z &&
      gate_z_abs(pos - z->last_z_pos) < GATE_ENC_Z_MIN_COUNTS) {
    return 0u;
  }

  z->z_count++;
  if (z->have_z) {
    z->counts_per_rev = pos - z->prev_z_pos;
  }
  z->prev_z_pos = pos;
  z->last_z_pos = pos;
  z->have_z = 1u;
  return 1u;
}
