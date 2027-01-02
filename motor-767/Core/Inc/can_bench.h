/* CAN1 bench for the CubeMars GL60 II take-up tension motor.
 * HAL only. Boot starts the peripheral and never transmits.
 * Live MIT ranges: P_MAX ±12.5 rad, V_MAX ±30 rad/s, T_MAX ±10 N·m. */
#ifndef CAN_BENCH_H
#define CAN_BENCH_H

#include <stdint.h>

typedef struct {
  uint32_t id;
  uint8_t dlc;
  uint8_t data[8];
} can_bench_frame_t;

void can_bench_init(void);
uint8_t can_bench_ready(void);
uint32_t can_bench_bitrate(void);
uint32_t can_bench_tx_count(void);
uint32_t can_bench_rx_count(void);
uint32_t can_bench_hal_error(void);
uint32_t can_bench_hal_state(void);
uint8_t can_bench_flag_ewg(void);
uint8_t can_bench_flag_epv(void);
uint8_t can_bench_flag_bof(void);
uint8_t can_bench_last_rx(can_bench_frame_t *frame);
void can_bench_drain(void);
int can_bench_send(uint32_t id, const uint8_t data[8]);
int can_bench_wait_rx(can_bench_frame_t *frame, uint32_t timeout_ms);
void can_bench_note_enabled(uint32_t id, uint8_t on);
void can_bench_note_pulse(uint8_t on);
uint8_t can_bench_motion_busy(void);

#endif /* CAN_BENCH_H */
