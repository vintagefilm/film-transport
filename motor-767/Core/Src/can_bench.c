#include "can_bench.h"
#include "cmsis_os.h"
#include "cubemars_mit.h"
#include "encoder_quad.h"
#include "main.h"
#include "motor_hw.h"
#include "panel_link.h"

/* Live GL60 II flash: P_MAX ±12.5 rad, V_MAX ±30 rad/s, T_MAX ±10 N·m.
 * cubemars_mit packs t_ff with that T_MAX. */

extern CAN_HandleTypeDef hcan1;

#define CAN_BENCH_BITRATE     1000000u
#define CAN_BENCH_TX_WAIT_MS  8u

static uint8_t can_ready;
static uint32_t tx_count;
static uint32_t rx_count;
static can_bench_frame_t last_rx;
static uint8_t last_rx_valid;
static uint32_t enabled_mask;
static uint8_t pulse_busy;

static void can_bench_service(void)
{
  /* MotionTask owns the 1 ms tick, panel drain, and encoder unwrap.
   * Yield so a CAN wait cannot stall STEP/DIR. */
  if (osKernelGetState() == osKernelRunning) {
    (void)osDelay(1);
  }
}

static uint8_t can_bench_txok(uint32_t mailbox)
{
  if (mailbox == CAN_TX_MAILBOX0) {
    return (__HAL_CAN_GET_FLAG(&hcan1, CAN_FLAG_TXOK0) != 0U) ? 1u : 0u;
  }
  if (mailbox == CAN_TX_MAILBOX1) {
    return (__HAL_CAN_GET_FLAG(&hcan1, CAN_FLAG_TXOK1) != 0U) ? 1u : 0u;
  }
  return (__HAL_CAN_GET_FLAG(&hcan1, CAN_FLAG_TXOK2) != 0U) ? 1u : 0u;
}

static void can_bench_note_rx(const CAN_RxHeaderTypeDef *hdr, const uint8_t data[8])
{
  uint8_t i;
  uint8_t n = (hdr->DLC > 8u) ? 8u : (uint8_t)hdr->DLC;

  last_rx.id = hdr->StdId;
  last_rx.dlc = n;
  for (i = 0u; i < 8u; i++) {
    last_rx.data[i] = (i < n) ? data[i] : 0u;
  }
  last_rx_valid = 1u;
  rx_count++;
}

void can_bench_drain(void)
{
  CAN_RxHeaderTypeDef hdr;
  uint8_t data[8];

  if (!can_ready) {
    return;
  }

  while (HAL_CAN_GetRxFifoFillLevel(&hcan1, CAN_RX_FIFO0) > 0u) {
    if (HAL_CAN_GetRxMessage(&hcan1, CAN_RX_FIFO0, &hdr, data) != HAL_OK) {
      break;
    }
    if (hdr.IDE == CAN_ID_STD) {
      can_bench_note_rx(&hdr, data);
    }
  }
}

void can_bench_init(void)
{
  CAN_FilterTypeDef filter = {0};

  can_ready = 0u;
  tx_count = 0u;
  rx_count = 0u;
  last_rx_valid = 0u;
  enabled_mask = 0u;
  pulse_busy = 0u;

  /* Accept every standard ID into FIFO0 so a reply on Master ID 0
   * or on the motor ID is captured. Mask 0x0000. */
  filter.FilterBank = 0;
  filter.FilterMode = CAN_FILTERMODE_IDMASK;
  filter.FilterScale = CAN_FILTERSCALE_32BIT;
  filter.FilterIdHigh = 0x0000;
  filter.FilterIdLow = 0x0000;
  filter.FilterMaskIdHigh = 0x0000;
  filter.FilterMaskIdLow = 0x0000;
  filter.FilterFIFOAssignment = CAN_RX_FIFO0;
  filter.FilterActivation = ENABLE;
  filter.SlaveStartFilterBank = 14;
  if (HAL_CAN_ConfigFilter(&hcan1, &filter) != HAL_OK) {
    return;
  }

  /* HAL_CAN_Start waits for a recessive bus. A missing or unpowered
   * transceiver must not halt the rest of the motor board. */
  if (HAL_CAN_Start(&hcan1) != HAL_OK) {
    return;
  }

  can_ready = 1u;
  /* Boot safety: start listening only. No enable, torque, or scan frame. */
}

uint8_t can_bench_ready(void)
{
  return can_ready;
}

uint32_t can_bench_bitrate(void)
{
  return CAN_BENCH_BITRATE;
}

uint32_t can_bench_tx_count(void)
{
  return tx_count;
}

uint32_t can_bench_rx_count(void)
{
  return rx_count;
}

uint32_t can_bench_hal_error(void)
{
  return HAL_CAN_GetError(&hcan1);
}

uint32_t can_bench_hal_state(void)
{
  return (uint32_t)HAL_CAN_GetState(&hcan1);
}

uint8_t can_bench_flag_ewg(void)
{
  return (__HAL_CAN_GET_FLAG(&hcan1, CAN_FLAG_EWG) != 0U) ? 1u : 0u;
}

uint8_t can_bench_flag_epv(void)
{
  return (__HAL_CAN_GET_FLAG(&hcan1, CAN_FLAG_EPV) != 0U) ? 1u : 0u;
}

uint8_t can_bench_flag_bof(void)
{
  return (__HAL_CAN_GET_FLAG(&hcan1, CAN_FLAG_BOF) != 0U) ? 1u : 0u;
}

uint8_t can_bench_last_rx(can_bench_frame_t *frame)
{
  if (!last_rx_valid || frame == 0) {
    return 0u;
  }
  *frame = last_rx;
  return 1u;
}

int can_bench_send(uint32_t id, const uint8_t data[8])
{
  CAN_TxHeaderTypeDef hdr = {0};
  uint32_t mailbox = 0u;
  uint32_t start;

  if (!can_ready || data == 0 || id > 0x7FFu) {
    return -1;
  }

  hdr.StdId = id;
  hdr.ExtId = 0u;
  hdr.IDE = CAN_ID_STD;
  hdr.RTR = CAN_RTR_DATA;
  hdr.DLC = 8u;
  hdr.TransmitGlobalTime = DISABLE;

  if (HAL_CAN_AddTxMessage(&hcan1, &hdr, data, &mailbox) != HAL_OK) {
    return -1;
  }

  start = HAL_GetTick();
  while (HAL_CAN_IsTxMessagePending(&hcan1, mailbox) != 0u) {
    can_bench_service();
    can_bench_drain();
    if ((uint32_t)(HAL_GetTick() - start) > CAN_BENCH_TX_WAIT_MS) {
      (void)HAL_CAN_AbortTxRequest(&hcan1, mailbox);
      return -2;
    }
  }

  /* Mailbox empty is not success. With AutoRetransmission off, a
   * missing ACK also frees the mailbox. TXOK is the HAL success flag. */
  if (!can_bench_txok(mailbox)) {
    return -3;
  }
  tx_count++;
  return 0;
}

int can_bench_wait_rx(can_bench_frame_t *frame, uint32_t timeout_ms)
{
  uint32_t start = HAL_GetTick();
  uint32_t before = rx_count;

  if (!can_ready) {
    return 0;
  }

  while ((uint32_t)(HAL_GetTick() - start) <= timeout_ms) {
    can_bench_service();
    can_bench_drain();
    if (rx_count != before && last_rx_valid) {
      if (frame != 0) {
        *frame = last_rx;
      }
      return 1;
    }
  }
  return 0;
}

void can_bench_note_enabled(uint32_t id, uint8_t on)
{
  uint32_t bit;

  if (id == 0u || id > 16u) {
    return;
  }
  bit = 1u << (id - 1u);
  if (on) {
    enabled_mask |= bit;
  } else {
    enabled_mask &= ~bit;
  }
}

void can_bench_note_pulse(uint8_t on)
{
  pulse_busy = on ? 1u : 0u;
}

uint8_t can_bench_motion_busy(void)
{
  return (enabled_mask != 0u || pulse_busy) ? 1u : 0u;
}
