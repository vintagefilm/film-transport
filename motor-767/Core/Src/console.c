#include "console.h"
#include "gate_encoder.h"
#include "main.h"

#include <stdio.h>
#include <string.h>

extern UART_HandleTypeDef huart3;

#define LINE_MAX 40u
#define STREAM_MS 125u /* 8 Hz, inside the 5-10 Hz bench window */
#define RX_RING_MASK 63u

static uint8_t rx_byte;
static volatile uint8_t rx_ring[RX_RING_MASK + 1u];
static volatile uint16_t rx_head;
static volatile uint16_t rx_tail;
static char line[LINE_MAX];
static uint8_t line_n;
static uint8_t streaming;
static uint8_t stream_drop;
static uint32_t stream_last_ms;
static uint8_t tx_buf[160];

static void console_write(const char *text, uint16_t len)
{
  uint32_t start;

  if (text == 0 || len == 0u) {
    return;
  }

  /* The 4 Hz motor log uses Transmit_IT on the same UART. Wait until
   * that transfer finishes so the two printers do not collide. */
  start = HAL_GetTick();
  while (huart3.gState != HAL_UART_STATE_READY) {
    if ((uint32_t)(HAL_GetTick() - start) > 20u) {
      return;
    }
  }
  /* 115200 8N1 is about 11.5 bytes/ms. Help is ~544 bytes (~47 ms).
   * A 40 ms cap truncated that reply around byte 464. */
  (void)HAL_UART_Transmit(&huart3, (uint8_t *)text, len,
                          ((uint32_t)len / 8U) + 50U);
}

static void console_puts(const char *text)
{
  console_write(text, (uint16_t)strlen(text));
}

static void console_help(void)
{
  console_puts(
      "\r\nUSART3 bench commands (115200 8N1):\r\n"
      "  help              this list\r\n"
      "  enc               one-shot pos, raw_cnt, z_count, counts_per_rev, rpm\r\n"
      "  enc stream        live encoder print at 8 Hz (enc watch is the same)\r\n"
      "  enc watch         same as enc stream\r\n"
      "  enc stop          stop the live print\r\n"
      "  enc zero          set pos and z_count to 0\r\n"
      "While streaming, any key stops the live print.\r\n"
      "One shaft turn of the Gate Counter Encoder is +/-10000 counts.\r\n"
      "The first Z pulse after boot or enc zero only latches; the next Z\r\n"
      "fills counts_per_rev.\r\n");
}

static void console_print_enc(void)
{
  int32_t pos = gate_encoder_pos();
  uint16_t raw = gate_encoder_raw_cnt();
  uint32_t z_count = gate_encoder_z_count();
  int32_t cpr = gate_encoder_counts_per_rev();
  int32_t rpm = gate_encoder_rpm_x100();
  int32_t rpm_abs = (rpm < 0) ? -rpm : rpm;
  int n;

  n = snprintf((char *)tx_buf, sizeof tx_buf,
               "ENC pos=%ld raw_cnt=%u z_count=%lu last_z_pos=%ld counts_per_rev=%ld rpm=%s%ld.%02ld\r\n",
               (long)pos,
               (unsigned)raw,
               (unsigned long)z_count,
               (long)gate_encoder_last_z_pos(),
               (long)cpr,
               (rpm < 0) ? "-" : "",
               (long)(rpm_abs / 100),
               (long)(rpm_abs % 100));
  if (n > 0) {
    console_write((char *)tx_buf, (uint16_t)n);
  }
}

static void console_stop_stream(void)
{
  if (!streaming) {
    return;
  }
  streaming = 0u;
  stream_drop = 1u;
  console_puts("enc stream stopped\r\n");
}

static int token_eq(const char *a, const char *b)
{
  return strcmp(a, b) == 0;
}

static void console_exec(char *cmd)
{
  char *arg;

  while (*cmd == ' ' || *cmd == '\t') {
    cmd++;
  }
  if (*cmd == '\0') {
    return;
  }

  arg = cmd;
  while (*arg != '\0' && *arg != ' ' && *arg != '\t') {
    arg++;
  }
  if (*arg != '\0') {
    *arg = '\0';
    arg++;
    while (*arg == ' ' || *arg == '\t') {
      arg++;
    }
  }

  if (token_eq(cmd, "help") || token_eq(cmd, "?")) {
    console_help();
    return;
  }

  if (!token_eq(cmd, "enc")) {
    console_puts("unknown command. type help\r\n");
    return;
  }

  if (*arg == '\0') {
    console_print_enc();
    return;
  }
  if (token_eq(arg, "stream") || token_eq(arg, "watch")) {
    streaming = 1u;
    stream_drop = 0u;
    stream_last_ms = HAL_GetTick() - STREAM_MS;
    console_puts("enc stream 8 Hz. any key or enc stop to halt\r\n");
    return;
  }
  if (token_eq(arg, "stop")) {
    if (streaming) {
      console_stop_stream();
    } else {
      console_puts("enc stream already stopped\r\n");
    }
    return;
  }
  if (token_eq(arg, "zero")) {
    gate_encoder_zero();
    console_puts("enc zeroed\r\n");
    console_print_enc();
    return;
  }

  console_puts("usage: enc | enc stream | enc watch | enc stop | enc zero\r\n");
}

static void rx_push(uint8_t byte)
{
  uint16_t head = rx_head;
  uint16_t next = (uint16_t)((head + 1u) & RX_RING_MASK);

  if (next == rx_tail) {
    return;
  }
  rx_ring[head] = byte;
  rx_head = next;
}

void console_rx_rearm(void)
{
  (void)HAL_UART_Receive_IT(&huart3, &rx_byte, 1u);
}

void console_rx_isr(void)
{
  rx_push(rx_byte);
  console_rx_rearm();
}

void console_init(void)
{
  rx_head = 0u;
  rx_tail = 0u;
  line_n = 0u;
  streaming = 0u;
  stream_drop = 0u;
  console_rx_rearm();
  console_puts("console: help | enc | enc stream | enc stop | enc zero\r\n");
}

uint8_t console_streaming(void)
{
  return streaming;
}

void console_poll(void)
{
  uint32_t now;

  if (huart3.RxState == HAL_UART_STATE_READY) {
    console_rx_rearm();
  }

  while (rx_tail != rx_head) {
    uint8_t byte = rx_ring[rx_tail];
    rx_tail = (uint16_t)((rx_tail + 1u) & RX_RING_MASK);

    if (streaming) {
      console_stop_stream();
    } else if (stream_drop) {
      /* Eat the rest of the line that stopped the stream, including
       * the leftover letters of "enc stop". */
      if (byte == (uint8_t)'\r' || byte == (uint8_t)'\n') {
        stream_drop = 0u;
        line_n = 0u;
      }
    } else if (byte == (uint8_t)'\r' || byte == (uint8_t)'\n') {
      console_puts("\r\n");
      line[line_n] = '\0';
      console_exec(line);
      line_n = 0u;
    } else if (byte == 0x08u || byte == 0x7Fu) {
      if (line_n > 0u) {
        line_n--;
        console_puts("\b \b");
      }
    } else if (byte >= 0x20u && byte < 0x7Fu && line_n + 1u < LINE_MAX) {
      line[line_n++] = (char)byte;
      console_write((char *)&byte, 1u);
    }
  }

  if (!streaming) {
    return;
  }

  now = HAL_GetTick();
  if ((uint32_t)(now - stream_last_ms) < STREAM_MS) {
    return;
  }
  stream_last_ms = now;
  console_print_enc();
}
