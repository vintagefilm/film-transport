/* Z-index latch with position blanking. No HAL.
 * PD14 EXTI has no digital filter, so one index crossing can fire
 * several rising edges a few counts apart. */
#ifndef GATE_Z_H
#define GATE_Z_H

#include <stdint.h>

#define GATE_ENC_Z_MIN_COUNTS 500

typedef struct {
  uint32_t z_count;
  int32_t last_z_pos;
  int32_t prev_z_pos;
  int32_t counts_per_rev;
  uint8_t have_z;
} gate_z_t;

void gate_z_init(gate_z_t *z);
/* Returns 1 if this edge was accepted, 0 if it was ringing. */
uint8_t gate_z_on_edge(gate_z_t *z, int32_t pos);

#endif /* GATE_Z_H */
