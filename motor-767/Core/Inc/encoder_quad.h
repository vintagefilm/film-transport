/* Quadrature encoder support, 2500 PPR, 10000 counts/rev in TI12.
 * ENC1 Gate Counter Encoder on TIM3 is the encoder still fitted.
 * ENC2 (TIM4) and ENC3 (TIM8) were removed from the machine. Their
 * timer and Z-index support stays in this build so the existing
 * `enc 2` / `enc 3` console lines keep the same format. The six
 * unwired inputs use internal pulldowns. */
#ifndef ENCODER_QUAD_H
#define ENCODER_QUAD_H

#include "gate_z.h"

#include <stdint.h>

#define ENCODER_QUAD_COUNT          3u
#define ENCODER_QUAD_PPR            2500
#define ENCODER_QUAD_COUNTS_PER_REV 10000

void encoder_quad_init(void);
void encoder_quad_poll(void);
void encoder_quad_zero(uint8_t index); /* 0 = all, 1..3 = one encoder */

const char *encoder_quad_label(uint8_t index);
int32_t encoder_quad_pos(uint8_t index);
uint16_t encoder_quad_raw_cnt(uint8_t index);
uint32_t encoder_quad_z_count(uint8_t index);
int32_t encoder_quad_last_z_pos(uint8_t index);
int32_t encoder_quad_counts_per_rev(uint8_t index);
int32_t encoder_quad_rpm_x100(uint8_t index);

#endif /* ENCODER_QUAD_H */
