/* Gate Counter Encoder 1: TIM3 quadrature on PB4/PB5, Z index on PD14.
 * 2500 PPR, 10000 counts/rev in TIM_ENCODERMODE_TI12. */
#ifndef GATE_ENCODER_H
#define GATE_ENCODER_H

#include "gate_z.h"

#include <stdint.h>

#define GATE_ENCODER_PPR           2500
#define GATE_ENCODER_COUNTS_PER_REV 10000

void gate_encoder_init(void);
void gate_encoder_poll(void);
void gate_encoder_zero(void);

int32_t gate_encoder_pos(void);
uint16_t gate_encoder_raw_cnt(void);
uint32_t gate_encoder_z_count(void);
int32_t gate_encoder_last_z_pos(void);
int32_t gate_encoder_counts_per_rev(void);
int32_t gate_encoder_rpm_x100(void);

#endif /* GATE_ENCODER_H */
