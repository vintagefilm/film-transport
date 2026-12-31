#include "console.h"
#include "encoder_quad.h"
#include "main.h"
#include "panel_motor.h"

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
static uint8_t stream_sel; /* 0 = all, 1..3 = one encoder */
static uint8_t stream_drop;
static uint32_t stream_last_ms;
static uint8_t tx_buf[192];
static panel_motor_t *bound_motor;

static void console_wind(char *arg);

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
  /* 115200 8N1 is about 11.5 bytes/ms. Keep the timeout generous so
   * multi-line help and a 3-encoder dump never truncate. */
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
      "  help                 this list\r\n"
      "  enc                  all three encoders\r\n"
      "  enc 1|2|3            one encoder: pos, raw_cnt, z_count,\r\n"
      "                       last_z_pos, counts_per_rev, rpm\r\n"
      "  enc stream           live print of all three at 8 Hz\r\n"
      "  enc stream 1|2|3     live print of one encoder\r\n"
      "  enc watch            same as enc stream\r\n"
      "  enc stop             stop the live print\r\n"
      "  enc zero             zero all three encoders\r\n"
      "  enc zero 1|2|3       zero one encoder\r\n"
      "  wind                 print feed/take-up A or B\r\n"
      "  wind A A             set feed and take-up wind, stopped only\r\n"
      "While streaming, any key stops the live print.\r\n"
      "ENC1 (gate) is the Gate Counter Encoder. ENC2 (dancer1) and\r\n"
      "ENC3 (dancer2) are the dancer encoders. One shaft turn is\r\n"
      "+/-10000 counts. The first Z after boot or enc zero only\r\n"
      "latches; the next Z fills counts_per_rev. Z edges closer than\r\n"
      "500 counts are treated as ringing.\r\n");
}

static uint8_t parse_index(const char *text)
{
  if (text[0] >= '1' && text[0] <= '3' && text[1] == '\0') {
    return (uint8_t)(text[0] - '0');
  }
  return 0xFFu;
}

static void console_print_one(uint8_t index)
{
  int32_t pos = encoder_quad_pos(index);
  uint16_t raw = encoder_quad_raw_cnt(index);
  uint32_t z_count = encoder_quad_z_count(index);
  int32_t cpr = encoder_quad_counts_per_rev(index);
  int32_t rpm = encoder_quad_rpm_x100(index);
  int32_t rpm_abs = (rpm < 0) ? -rpm : rpm;
  int n;

  n = snprintf((char *)tx_buf, sizeof tx_buf,
               "%s pos=%ld raw_cnt=%u z_count=%lu last_z_pos=%ld counts_per_rev=%ld rpm=%s%ld.%02ld\r\n",
               encoder_quad_label(index),
               (long)pos,
               (unsigned)raw,
               (unsigned long)z_count,
               (long)encoder_quad_last_z_pos(index),
               (long)cpr,
               (rpm < 0) ? "-" : "",
               (long)(rpm_abs / 100),
               (long)(rpm_abs % 100));
  if (n > 0) {
    console_write((char *)tx_buf, (uint16_t)n);
  }
}

static void console_print_sel(uint8_t sel)
{
  uint8_t i;

  if (sel >= 1u && sel <= ENCODER_QUAD_COUNT) {
    console_print_one(sel);
    return;
  }
  for (i = 1u; i <= ENCODER_QUAD_COUNT; i++) {
    console_print_one(i);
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

static void split_arg(char *arg, char **first, char **second)
{
  *first = arg;
  *second = arg;
  while (**second != '\0' && **second != ' ' && **second != '\t') {
    (*second)++;
  }
  if (**second != '\0') {
    **second = '\0';
    (*second)++;
    while (**second == ' ' || **second == '\t') {
      (*second)++;
    }
  }
}

static void console_exec(char *cmd)
{
  char *arg;
  char *verb;
  char *which;
  uint8_t index;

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

  if (token_eq(cmd, "wind")) {
    console_wind(arg);
    return;
  }

  if (!token_eq(cmd, "enc")) {
    console_puts("unknown command. type help\r\n");
    return;
  }

  if (*arg == '\0') {
    console_print_sel(0u);
    return;
  }

  split_arg(arg, &verb, &which);

  index = parse_index(verb);
  if (index != 0xFFu && *which == '\0') {
    console_print_one(index);
    return;
  }

  if (token_eq(verb, "stream") || token_eq(verb, "watch")) {
    stream_sel = 0u;
    if (*which != '\0') {
      index = parse_index(which);
      if (index == 0xFFu) {
        console_puts("usage: enc stream | enc stream 1|2|3\r\n");
        return;
      }
      stream_sel = index;
    }
    streaming = 1u;
    stream_drop = 0u;
    stream_last_ms = HAL_GetTick() - STREAM_MS;
    console_puts("enc stream 8 Hz. any key or enc stop to halt\r\n");
    return;
  }
  if (token_eq(verb, "stop")) {
    if (streaming) {
      console_stop_stream();
    } else {
      console_puts("enc stream already stopped\r\n");
    }
    return;
  }
  if (token_eq(verb, "zero")) {
    index = 0u;
    if (*which != '\0') {
      index = parse_index(which);
      if (index == 0xFFu) {
        console_puts("usage: enc zero | enc zero 1|2|3\r\n");
        return;
      }
    }
    encoder_quad_zero(index);
    console_puts("enc zeroed\r\n");
    console_print_sel(index);
    return;
  }

  console_puts("usage: enc | enc 1|2|3 | enc stream | enc stop | enc zero\r\n");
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

void console_bind_motor(panel_motor_t *motor)
{
  bound_motor = motor;
}

static uint8_t parse_wind_token(const char *text, uint8_t *wind)
{
  if (text == 0 || wind == 0) {
    return 0u;
  }
  if ((text[0] == 'A' || text[0] == 'a') && text[1] == '\0') {
    *wind = LINK_WIND_A;
    return 1u;
  }
  if ((text[0] == 'B' || text[0] == 'b') && text[1] == '\0') {
    *wind = LINK_WIND_B;
    return 1u;
  }
  return 0u;
}

static void console_wind(char *arg)
{
  char *feed_txt;
  char *take_txt;
  uint8_t feed;
  uint8_t take;
  char reply[48];
  int n;

  if (bound_motor == 0) {
    console_puts("wind unavailable\r\n");
    return;
  }
  if (arg == 0 || *arg == '\0') {
    n = snprintf(reply, sizeof reply, "wind=%s alm1=%u alm2=%u\r\n",
                 panel_motor_wind_text(bound_motor),
                 (unsigned)bound_motor->alarm1,
                 (unsigned)bound_motor->alarm2);
    if (n > 0) {
      console_write(reply, (uint16_t)n);
    }
    return;
  }

  split_arg(arg, &feed_txt, &take_txt);
  if (*take_txt == '\0' && feed_txt[2] == '\0' && feed_txt[1] != '\0') {
    char feed_one[2];
    char take_one[2];
    feed_one[0] = feed_txt[0];
    feed_one[1] = '\0';
    take_one[0] = feed_txt[1];
    take_one[1] = '\0';
    if (!parse_wind_token(feed_one, &feed) || !parse_wind_token(take_one, &take)) {
      console_puts("usage: wind | wind A A | wind A B\r\n");
      return;
    }
  } else if (!parse_wind_token(feed_txt, &feed) ||
             !parse_wind_token(take_txt, &take)) {
    console_puts("usage: wind | wind A A | wind A B\r\n");
    return;
  }

  if (!panel_motor_request_wind(bound_motor, 0u, feed, take, 0u)) {
    if (bound_motor->wind_ack_reason == LINK_WIND_MOVING) {
      console_puts("wind refused: transport moving\r\n");
    } else {
      console_puts("wind refused: bad value\r\n");
    }
    return;
  }
  n = snprintf(reply, sizeof reply, "wind ok %s\r\n",
               panel_motor_wind_text(bound_motor));
  if (n > 0) {
    console_write(reply, (uint16_t)n);
  }
}

void console_init(void)
{
  rx_head = 0u;
  rx_tail = 0u;
  line_n = 0u;
  streaming = 0u;
  stream_sel = 0u;
  stream_drop = 0u;
  console_rx_rearm();
  console_puts("console: help | enc | wind | enc stream | enc stop | enc zero\r\n");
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
  console_print_sel(stream_sel);
}
