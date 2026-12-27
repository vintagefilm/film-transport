#include "panel_link.h"
#include "console.h"
#include "main.h"

#include <string.h>

extern UART_HandleTypeDef huart4;

#define RX_RING_MASK 255u

static uint8_t rx_byte;
static volatile uint8_t rx_ring[RX_RING_MASK + 1u];
static volatile uint16_t rx_head;
static volatile uint16_t rx_tail;
static volatile uint8_t rx_reset_parser;
static volatile uint32_t rx_dropped;
static volatile uint32_t rx_errors;
static uint8_t tx_buf[4u + LINK_MAX_PAYLOAD];

static void rx_push(uint8_t byte)
{
  uint16_t head = rx_head;
  uint16_t next = (uint16_t)((head + 1u) & RX_RING_MASK);

  if (next == rx_tail) {
    rx_dropped++;
    return;
  }
  rx_ring[head] = byte;
  rx_head = next;
}

static void rx_arm(void)
{
  __HAL_UART_SEND_REQ(&huart4, UART_RXDATA_FLUSH_REQUEST);
  (void)HAL_UART_Receive_IT(&huart4, &rx_byte, 1u);
}

void panel_link_start(void)
{
  rx_head = 0u;
  rx_tail = 0u;
  rx_reset_parser = 0u;
  rx_arm();
}

void panel_link_drain(panel_motor_t *motor)
{
  if (rx_reset_parser) {
    rx_reset_parser = 0u;
    panel_motor_rx_reset(motor);
  }

  while (rx_tail != rx_head) {
    uint8_t byte = rx_ring[rx_tail];
    rx_tail = (uint16_t)((rx_tail + 1u) & RX_RING_MASK);
    panel_motor_rx_byte(motor, byte);
  }
}

void panel_link_poll(void)
{
  if (huart4.RxState == HAL_UART_STATE_READY) {
    rx_arm();
  }
}

uint32_t panel_link_drops(void)
{
  return rx_dropped;
}

uint32_t panel_link_errors(void)
{
  return rx_errors;
}

void panel_link_send(const uint8_t *data, uint16_t len)
{
  if (data == 0 || len == 0u || len > sizeof tx_buf) {
    return;
  }
  if (huart4.gState != HAL_UART_STATE_READY) {
    return;
  }
  memcpy(tx_buf, data, len);
  (void)HAL_UART_Transmit_IT(&huart4, tx_buf, len);
}

void HAL_UART_TxCpltCallback(UART_HandleTypeDef *huart)
{
  if (huart->Instance == USART3) {
    console_tx_cplt();
  }
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
  if (huart->Instance == USART3) {
    console_rx_isr();
    return;
  }
  if (huart->Instance != UART4) {
    return;
  }
  rx_push(rx_byte);
  (void)HAL_UART_Receive_IT(huart, &rx_byte, 1u);
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
  /* USART3 TX errors leave gState ready again; the log uses that state
   * and does not keep a separate busy flag. Rearm RX so a console
   * overrun cannot leave the bench port deaf. */
  if (huart->Instance == USART3) {
    if (huart->RxState == HAL_UART_STATE_READY) {
      console_rx_rearm();
    }
    return;
  }
  if (huart->Instance != UART4) {
    return;
  }
  /* Overrun is blocking: HAL has already stopped RX. Framing/noise is
   * not, but the byte is garbage either way. Restart the interrupt
   * receive and drop the half-built frame. */
  rx_errors++;
  rx_reset_parser = 1u;
  /* A blocking error (overrun) has already stopped RX. Rearm it.
   * A framing error leaves the receive running; flushing here would
   * eat the next good byte. */
  if (huart->RxState == HAL_UART_STATE_READY) {
    rx_arm();
  }
}
