#include "console.h"
#include "can_bench.h"
#include "can_cli_parse.h"
#include "cmsis_os.h"
#include "cubemars_mit.h"
#include "encoder_quad.h"
#include "main.h"
#include "alarm_cli.h"
#include "panel_motor.h"
#include "lamp_hw.h"
#include "lamp_test.h"
#include "motor_hw.h"
#include "panel_link.h"

#include <stdio.h>
#include <string.h>

extern UART_HandleTypeDef huart3;

#define LINE_MAX 96u
#define STREAM_MS 125u /* 8 Hz, inside the 5-10 Hz bench window */
#define RX_RING_MASK 63u
#define CAN_REPLY_MS 20u
#define CAN_SCAN_MS 15u
#define CAN_PULSE_SETTLE_MS 10u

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
static uint8_t tx_buf[256];

static volatile uint8_t tx_busy;
static uint8_t tx_chunk[48];

void console_tx_cplt(void)
{
  tx_busy = 0u;
}

static void console_wait_tx(void)
{
  uint32_t start = HAL_GetTick();

  while (tx_busy || huart3.gState != HAL_UART_STATE_READY) {
    if (osKernelGetState() == osKernelRunning) {
      (void)osDelay(1);
    }
    if ((uint32_t)(HAL_GetTick() - start) > 50u) {
      return;
    }
  }
}

static panel_motor_t *bound_motor;
static void console_wind(char *arg);
static void console_alm(char *arg);

static void console_write(const char *text, uint16_t len)
{
  uint16_t off = 0u;

  if (text == 0 || len == 0u) {
    return;
  }

  /* USART3 TX is interrupt-driven. MotionTask keeps running while this
   * task waits for each chunk. 115200 8N1 is about 11.5 bytes/ms. */
  while (off < len) {
    uint16_t chunk = (uint16_t)(len - off);
    uint16_t i;

    if (chunk > (uint16_t)sizeof tx_chunk) {
      chunk = (uint16_t)sizeof tx_chunk;
    }
    console_wait_tx();
    for (i = 0u; i < chunk; i++) {
      tx_chunk[i] = (uint8_t)text[off + i];
    }
    tx_busy = 1u;
    if (HAL_UART_Transmit_IT(&huart3, tx_chunk, chunk) != HAL_OK) {
      tx_busy = 0u;
      return;
    }
    console_wait_tx();
    off = (uint16_t)(off + chunk);
  }
}

void console_puts(const char *text)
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
      "  alm                  print reel alarm config\r\n"
      "  alm 1|2 on|off|normal|invert\r\n"
      "                       off ignores that input; invert: low = alarm\r\n"
      "                       invert can hide an unplugged wire, which reads high\r\n"
      "  can status           CAN1 HAL state, bitrate, tx/rx, errors\r\n"
      "  can scan             Exit Motor Mode probe of IDs 0x01..0x10\r\n"
      "  can enable [id]      Enter Motor Mode, default id 0x01\r\n"
      "  can disable [id]     Exit Motor Mode, default id 0x01\r\n"
      "  can zero [id]        Zero Position, default id 0x01\r\n"
      "  can pulse [id] <nm> <ms>\r\n"
      "                       Stage 4 torque pulse, |nm|<=0.15, 1..200 ms\r\n"
      "  can raw <id> <b0> <b1> <b2> <b3> <b4> <b5> <b6> <b7>\r\n"
      "                       send one 8-byte frame; bytes are hex.\r\n"
      "                       can raw is not torque-capped; can pulse is\r\n"
      "  lamp test 1|2|3|4    one COB lamp, 20 us at 500 Hz for 2 s\r\n"
      "  lamp stop            cut the lamp test now\r\n"
      "While streaming, any key stops the live print.\r\n"
      "ENC1 (gate) is the Gate Counter Encoder. ENC2 (dancer1) and\r\n"
      "ENC3 (dancer2) are the dancer encoders. One shaft turn is\r\n"
      "+/-10000 counts. The first Z after boot or enc zero only\r\n"
      "latches; the next Z fills counts_per_rev. Z edges closer than\r\n"
      "500 counts are treated as ringing.\r\n"
      "CAN1 is 1 Mbit/s on PD0/PD1 for the CubeMars GL60 II. Boot\r\n"
      "starts CAN1 and never transmits. Live GL60 II flash:\r\n"
      "P_MAX=12.5 rad, V_MAX=30 rad/s, T_MAX=10 N.m.\r\n"
      "MIT torque: t_ff=(int)((nm+10)*4096/20). 0 N.m is 0x800.\r\n");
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

static char *next_token(char **cursor)
{
  char *start;

  while (**cursor == ' ' || **cursor == '\t') {
    (*cursor)++;
  }
  if (**cursor == '\0') {
    return 0;
  }
  start = *cursor;
  while (**cursor != '\0' && **cursor != ' ' && **cursor != '\t') {
    (*cursor)++;
  }
  if (**cursor != '\0') {
    **cursor = '\0';
    (*cursor)++;
  }
  return start;
}

static int parse_nm_mnm(const char *text, int32_t *out)
{
  int sign = 1;
  int32_t whole = 0;
  int32_t frac = 0;
  int32_t scale = 1;
  uint8_t digits = 0u;

  if (text == 0 || *text == '\0') {
    return 0;
  }
  if (*text == '+') {
    text++;
  } else if (*text == '-') {
    sign = -1;
    text++;
  }
  while (*text >= '0' && *text <= '9') {
    whole = (whole * 10) + (*text - '0');
    digits++;
    text++;
    if (whole > 10) {
      return 0;
    }
  }
  if (*text == '.') {
    text++;
    while (*text >= '0' && *text <= '9' && scale < 1000) {
      frac = (frac * 10) + (*text - '0');
      scale *= 10;
      digits++;
      text++;
    }
    while (*text >= '0' && *text <= '9') {
      digits++;
      text++;
    }
  }
  if (digits == 0u || *text != '\0') {
    return 0;
  }
  *out = sign * ((whole * 1000) + ((frac * 1000) / scale));
  return 1;
}

static const char *can_state_name(uint32_t state)
{
  switch (state) {
  case HAL_CAN_STATE_RESET:
    return "RESET";
  case HAL_CAN_STATE_READY:
    return "READY";
  case HAL_CAN_STATE_LISTENING:
    return "LISTENING";
  case HAL_CAN_STATE_SLEEP_PENDING:
    return "SLEEP_PENDING";
  case HAL_CAN_STATE_SLEEP_ACTIVE:
    return "SLEEP_ACTIVE";
  case HAL_CAN_STATE_ERROR:
    return "ERROR";
  default:
    return "UNKNOWN";
  }
}

static void console_print_frame(const char *tag, const can_bench_frame_t *frame)
{
  cubemars_mit_reply_t reply;
  int n;

  n = snprintf((char *)tx_buf, sizeof tx_buf,
               "%s id=0x%03lX dlc=%u data=%02X %02X %02X %02X %02X %02X %02X %02X\r\n",
               tag,
               (unsigned long)frame->id,
               (unsigned)frame->dlc,
               frame->data[0], frame->data[1], frame->data[2], frame->data[3],
               frame->data[4], frame->data[5], frame->data[6], frame->data[7]);
  if (n > 0) {
    console_write((char *)tx_buf, (uint16_t)n);
  }

  if (frame->dlc >= 6u) {
    cubemars_mit_unpack_reply(frame->data, &reply);
    n = snprintf((char *)tx_buf, sizeof tx_buf,
                 "  mit motor_id=%u err=0x%X pos=0x%04X vel=0x%03X torque=0x%03X drv_temp=%d mot_temp=%d\r\n",
                 (unsigned)reply.motor_id,
                 (unsigned)reply.err,
                 (unsigned)reply.pos,
                 (unsigned)reply.vel,
                 (unsigned)reply.torque,
                 (int)reply.drive_temp_c,
                 (int)reply.motor_temp_c);
    if (n > 0) {
      console_write((char *)tx_buf, (uint16_t)n);
    }
  }
}

static void console_print_rx_or_none(uint32_t before)
{
  can_bench_frame_t frame;

  if (can_bench_rx_count() != before && can_bench_last_rx(&frame)) {
    console_print_frame("rx", &frame);
    return;
  }
  if (can_bench_wait_rx(&frame, CAN_REPLY_MS)) {
    console_print_frame("rx", &frame);
    return;
  }
  console_puts("rx none\r\n");
}

static int can_parse_optional_id(char **cursor, uint32_t *id)
{
  char *tok = next_token(cursor);

  *id = CUBEMARS_MIT_DEFAULT_ID;
  if (tok == 0) {
    return 1;
  }
  return can_cli_parse_u32(tok, 0x7FFu, id);
}

static void console_can_status(void)
{
  can_bench_frame_t frame;
  int n;

  n = snprintf((char *)tx_buf, sizeof tx_buf,
               "CAN1 state=%s bitrate=%lu tx_count=%lu rx_count=%lu hal_err=0x%08lX esr ewg=%u epv=%u bof=%u ready=%u\r\n",
               can_state_name(can_bench_hal_state()),
               (unsigned long)can_bench_bitrate(),
               (unsigned long)can_bench_tx_count(),
               (unsigned long)can_bench_rx_count(),
               (unsigned long)can_bench_hal_error(),
               (unsigned)can_bench_flag_ewg(),
               (unsigned)can_bench_flag_epv(),
               (unsigned)can_bench_flag_bof(),
               (unsigned)can_bench_ready());
  if (n > 0) {
    console_write((char *)tx_buf, (uint16_t)n);
  }
  if (can_bench_last_rx(&frame)) {
    console_print_frame("last_rx", &frame);
  } else {
    console_puts("last_rx none\r\n");
  }
}

static void console_can_scan(void)
{
  uint8_t data[8];
  uint32_t id;
  uint8_t found = 0u;
  int n;

  cubemars_mit_pack_special(CUBEMARS_MIT_EXIT, data);
  console_puts("can scan 0x01..0x10 Exit Motor Mode\r\n");
  for (id = 0x01u; id <= 0x10u; id++) {
    uint32_t before;
    can_bench_frame_t frame;

    can_bench_drain();
    before = can_bench_rx_count();
    if (can_bench_send(id, data) != 0) {
      n = snprintf((char *)tx_buf, sizeof tx_buf,
                   "id=0x%02lX tx fail hal_err=0x%08lX\r\n",
                   (unsigned long)id,
                   (unsigned long)can_bench_hal_error());
      if (n > 0) {
        console_write((char *)tx_buf, (uint16_t)n);
      }
      continue;
    }
    if (can_bench_rx_count() != before || can_bench_wait_rx(&frame, CAN_SCAN_MS)) {
      found = 1u;
      n = snprintf((char *)tx_buf, sizeof tx_buf, "reply to id=0x%02lX\r\n",
                   (unsigned long)id);
      if (n > 0) {
        console_write((char *)tx_buf, (uint16_t)n);
      }
      if (can_bench_last_rx(&frame)) {
        console_print_frame("rx", &frame);
      }
    }
  }
  if (!found) {
    console_puts("can scan: no replies\r\n");
  }
}

static void console_can_special(uint8_t cmd, char *args, const char *usage)
{
  uint32_t id;
  uint8_t data[8];
  uint32_t before;
  int n;

  if (lamp_hw_active() && cmd != CUBEMARS_MIT_EXIT) {
    console_puts("can rejected: lamp test running\r\n");
    return;
  }
  if (!can_parse_optional_id(&args, &id) || next_token(&args) != 0) {
    console_puts(usage);
    return;
  }

  cubemars_mit_pack_special(cmd, data);
  can_bench_drain();
  before = can_bench_rx_count();
  n = snprintf((char *)tx_buf, sizeof tx_buf,
               "tx id=0x%03lX data=%02X %02X %02X %02X %02X %02X %02X %02X\r\n",
               (unsigned long)id,
               data[0], data[1], data[2], data[3],
               data[4], data[5], data[6], data[7]);
  if (n > 0) {
    console_write((char *)tx_buf, (uint16_t)n);
  }
  if (can_bench_send(id, data) != 0) {
    n = snprintf((char *)tx_buf, sizeof tx_buf,
                 "tx fail hal_err=0x%08lX\r\n",
                 (unsigned long)can_bench_hal_error());
    if (n > 0) {
      console_write((char *)tx_buf, (uint16_t)n);
    }
  } else if (cmd == CUBEMARS_MIT_ENTER) {
    can_bench_note_enabled(id, 1u);
  } else if (cmd == CUBEMARS_MIT_EXIT) {
    can_bench_note_enabled(id, 0u);
  }
  console_print_rx_or_none(before);
}

/* ENC3 was removed, so can pulse reads the GL60 II MIT position reply.
 * A zero-torque frame is the query; the motor answers with its position. */
static uint8_t console_mit_pos_query(uint32_t id, uint16_t *pos)
{
  uint8_t zero[8];
  can_bench_frame_t frame;
  cubemars_mit_reply_t reply;
  uint32_t before;

  cubemars_mit_pack_torque(0, zero);
  can_bench_drain();
  before = can_bench_rx_count();
  if (can_bench_send(id, zero) != 0) {
    return 0u;
  }
  if (can_bench_rx_count() == before &&
      !can_bench_wait_rx(&frame, CAN_REPLY_MS)) {
    return 0u;
  }
  if (!can_bench_last_rx(&frame) || frame.dlc < 6u) {
    return 0u;
  }
  cubemars_mit_unpack_reply(frame.data, &reply);
  *pos = reply.pos;
  return 1u;
}

static void console_can_pulse(char *args)
{
  char *tok1 = next_token(&args);
  char *tok2 = next_token(&args);
  char *tok3 = next_token(&args);
  uint32_t id = CUBEMARS_MIT_DEFAULT_ID;
  uint32_t ms = 0u;
  int32_t nm_mnm = 0;
  uint8_t data[8];
  uint8_t zero[8];
  uint16_t before_pos = 0u;
  uint16_t after_pos = 0u;
  uint8_t before_ok;
  uint8_t after_ok;
  uint32_t rx_before;
  uint32_t start;
  int n;

  if (lamp_hw_active()) {
    console_puts("can rejected: lamp test running\r\n");
    return;
  }
  if (tok1 == 0 || tok2 == 0 || next_token(&args) != 0) {
    console_puts("usage: can pulse [id] <nm> <ms>\r\n");
    return;
  }
  if (tok3 != 0) {
    if (!can_cli_parse_u32(tok1, 0x7FFu, &id) || !parse_nm_mnm(tok2, &nm_mnm) ||
        !can_cli_parse_u32(tok3, 1000u, &ms)) {
      console_puts("usage: can pulse [id] <nm> <ms>\r\n");
      return;
    }
  } else if (!parse_nm_mnm(tok1, &nm_mnm) || !can_cli_parse_u32(tok2, 1000u, &ms)) {
    console_puts("usage: can pulse [id] <nm> <ms>\r\n");
    return;
  }

  if (nm_mnm > CUBEMARS_MIT_PULSE_MAX_MNM || nm_mnm < -CUBEMARS_MIT_PULSE_MAX_MNM) {
    console_puts("can pulse rejected: |nm| must be <= 0.15\r\n");
    return;
  }
  if (ms < 1u || ms > 200u) {
    console_puts("can pulse rejected: ms must be 1..200\r\n");
    return;
  }

  cubemars_mit_pack_torque(nm_mnm, data);
  cubemars_mit_pack_torque(0, zero);
  before_ok = console_mit_pos_query(id, &before_pos);

  n = snprintf((char *)tx_buf, sizeof tx_buf,
               "can pulse id=0x%03lX nm_mnm=%ld ms=%lu t_ff=0x%03X\r\n",
               (unsigned long)id,
               (long)nm_mnm,
               (unsigned long)ms,
               (unsigned)cubemars_mit_torque_u12(nm_mnm));
  if (n > 0) {
    console_write((char *)tx_buf, (uint16_t)n);
  }

  can_bench_drain();
  rx_before = can_bench_rx_count();
  can_bench_note_pulse(1u);
  if (can_bench_send(id, data) != 0) {
    console_puts("tx torque fail\r\n");
  }

  start = HAL_GetTick();
  while ((uint32_t)(HAL_GetTick() - start) < ms) {
    if (osKernelGetState() == osKernelRunning) {
      (void)osDelay(1);
    }
    can_bench_drain();
  }

  /* Always drop torque, even if the pulse frame failed. Retry the
   * zero frame, then Exit Motor Mode, before warning the operator. */
  {
    uint8_t attempt;
    uint8_t stopped = 0u;
    uint8_t exit_mode[8];

    for (attempt = 0u; attempt < 5u; attempt++) {
      if (can_bench_send(id, zero) == 0) {
        stopped = 1u;
        break;
      }
    }
    if (!stopped) {
      cubemars_mit_pack_special(CUBEMARS_MIT_EXIT, exit_mode);
      for (attempt = 0u; attempt < 3u; attempt++) {
        if (can_bench_send(id, exit_mode) == 0) {
          console_puts("tx zero-torque fail; sent Exit Motor Mode\r\n");
          stopped = 1u;
          break;
        }
      }
    }
    if (!stopped) {
      console_puts("MOTOR MAY STILL BE ENERGISED, cut power\r\n");
    }
  }

  start = HAL_GetTick();
  while ((uint32_t)(HAL_GetTick() - start) < CAN_PULSE_SETTLE_MS) {
    if (osKernelGetState() == osKernelRunning) {
      (void)osDelay(1);
    }
    can_bench_drain();
  }
  after_ok = console_mit_pos_query(id, &after_pos);
  if (before_ok && after_ok) {
    n = snprintf((char *)tx_buf, sizeof tx_buf,
                 "mit pos before=0x%04X after=0x%04X delta=%d\r\n",
                 (unsigned)before_pos,
                 (unsigned)after_pos,
                 (int)(int16_t)(after_pos - before_pos));
  } else {
    n = snprintf((char *)tx_buf, sizeof tx_buf, "mit pos none\r\n");
  }
  if (n > 0) {
    console_write((char *)tx_buf, (uint16_t)n);
  }
  console_print_rx_or_none(rx_before);
  can_bench_note_pulse(0u);
}

static void console_can_raw(char *args)
{
  uint32_t id;
  uint8_t data[8];
  uint8_t i;
  uint32_t before;
  int n;

  if (lamp_hw_active()) {
    console_puts("can rejected: lamp test running\r\n");
    return;
  }

  {
    char *tok = next_token(&args);
    if (tok == 0 || !can_cli_parse_u32(tok, 0x7FFu, &id)) {
      console_puts("usage: can raw <id> <b0> <b1> <b2> <b3> <b4> <b5> <b6> <b7>\r\n");
      return;
    }
  }
  for (i = 0u; i < 8u; i++) {
    char *tok = next_token(&args);
    if (tok == 0 || !can_cli_parse_hex_byte(tok, &data[i])) {
      console_puts("usage: can raw <id> <b0> <b1> <b2> <b3> <b4> <b5> <b6> <b7>\r\n");
      return;
    }
  }
  if (next_token(&args) != 0) {
    console_puts("usage: can raw <id> <b0> <b1> <b2> <b3> <b4> <b5> <b6> <b7>\r\n");
    return;
  }

  can_bench_drain();
  before = can_bench_rx_count();
  n = snprintf((char *)tx_buf, sizeof tx_buf,
               "tx id=0x%03lX data=%02X %02X %02X %02X %02X %02X %02X %02X\r\n",
               (unsigned long)id,
               data[0], data[1], data[2], data[3],
               data[4], data[5], data[6], data[7]);
  if (n > 0) {
    console_write((char *)tx_buf, (uint16_t)n);
  }
  if (can_bench_send(id, data) != 0) {
    console_puts("tx fail\r\n");
  }
  console_print_rx_or_none(before);
}

static void console_can(char *arg)
{
  char *verb;
  char *rest;

  if (*arg == '\0') {
    console_puts("usage: can status | scan | enable | disable | zero | pulse | raw\r\n");
    return;
  }

  split_arg(arg, &verb, &rest);

  if (token_eq(verb, "status")) {
    if (*rest != '\0') {
      console_puts("usage: can status\r\n");
      return;
    }
    console_can_status();
    return;
  }
  if (token_eq(verb, "scan")) {
    if (*rest != '\0') {
      console_puts("usage: can scan\r\n");
      return;
    }
    console_can_scan();
    return;
  }
  if (token_eq(verb, "enable")) {
    console_can_special(CUBEMARS_MIT_ENTER, rest, "usage: can enable [id]\r\n");
    return;
  }
  if (token_eq(verb, "disable")) {
    console_can_special(CUBEMARS_MIT_EXIT, rest, "usage: can disable [id]\r\n");
    return;
  }
  if (token_eq(verb, "zero")) {
    console_can_special(CUBEMARS_MIT_ZERO, rest, "usage: can zero [id]\r\n");
    return;
  }
  if (token_eq(verb, "pulse")) {
    console_can_pulse(rest);
    return;
  }
  if (token_eq(verb, "raw")) {
    console_can_raw(rest);
    return;
  }

  console_puts("usage: can status | scan | enable | disable | zero | pulse | raw\r\n");
}

static void console_lamp(char *arg)
{
  char *verb;
  char *which;
  int rc;

  if (arg == 0 || *arg == '\0') {
    lamp_hw_stop();
    console_puts("usage: lamp test 1|2|3|4 | lamp stop\r\n");
    return;
  }

  split_arg(arg, &verb, &which);

  if (token_eq(verb, "stop")) {
    if (*which != '\0') {
      lamp_hw_stop();
      console_puts("usage: lamp stop\r\n");
      return;
    }
    lamp_hw_stop();
    if (!lamp_hw_active()) {
      lamp_hw_print_report();
    }
    return;
  }

  if (!token_eq(verb, "test") || which[0] < '1' || which[0] > '4' ||
      which[1] != '\0') {
    lamp_hw_stop();
    console_puts("usage: lamp test 1|2|3|4 | lamp stop\r\n");
    return;
  }

  rc = lamp_hw_start((uint8_t)(which[0] - '0'));
  if (rc == LAMP_TEST_BUSY) {
    console_puts("lamp test rejected: already running\r\n");
    return;
  }
  if (rc == LAMP_TEST_MOTORS) {
    console_puts("lamp test rejected: motor moving or commanded\r\n");
    return;
  }
  if (rc != LAMP_TEST_OK) {
    console_puts("lamp test rejected\r\n");
    return;
  }
  console_puts("lamp test started\r\n");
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

  if (token_eq(cmd, "alm")) {
    console_alm(arg);
    return;
  }

  if (token_eq(cmd, "can")) {
    console_can(arg);
    return;
  }

  if (token_eq(cmd, "lamp")) {
    console_lamp(arg);
    return;
  }

  if (!token_eq(cmd, "enc")) {
    lamp_hw_stop();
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
  uint8_t accepted;
  uint8_t reason;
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

  taskENTER_CRITICAL();
  accepted = panel_motor_request_wind(bound_motor, 0u, feed, take, 0u);
  reason = bound_motor->wind_ack_reason;
  taskEXIT_CRITICAL();
  if (!accepted) {
    if (reason == LINK_WIND_MOVING) {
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

static void console_alm(char *arg)
{
  alarm_cli_t cmd;
  char reply[64];
  int n;
  uint8_t on;
  uint8_t invert;

  if (bound_motor == 0) {
    console_puts("alm unavailable\r\n");
    return;
  }
  cmd = alarm_cli_parse(arg);
  if (cmd.kind == ALARM_CLI_BAD) {
    console_puts("usage: alm | alm 1|2 on|off|normal|invert\r\n");
    return;
  }
  if (cmd.kind != ALARM_CLI_PRINT) {
    taskENTER_CRITICAL();
    on = (cmd.reel == 1u) ? bound_motor->alm1_on : bound_motor->alm2_on;
    invert = (cmd.reel == 1u) ? bound_motor->alm1_invert : bound_motor->alm2_invert;
    if (cmd.kind == ALARM_CLI_ON) {
      on = 1u;
    } else if (cmd.kind == ALARM_CLI_OFF) {
      on = 0u;
    } else if (cmd.kind == ALARM_CLI_NORMAL) {
      invert = 0u;
    } else if (cmd.kind == ALARM_CLI_INVERT) {
      invert = 1u;
    }
    panel_motor_set_alarm_cfg(bound_motor, cmd.reel, on, invert);
    taskEXIT_CRITICAL();
  }
  n = snprintf(reply, sizeof reply, "alm acfg=%s lat1=%u lat2=%u alm1=%u alm2=%u\r\n",
               panel_motor_alarm_cfg_text(bound_motor),
               (unsigned)bound_motor->lat1,
               (unsigned)bound_motor->lat2,
               (unsigned)bound_motor->alarm1,
               (unsigned)bound_motor->alarm2);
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
  console_puts("console: help | enc | wind | alm | enc stream | enc stop | enc zero | can | lamp\r\n");
}

uint8_t console_streaming(void)
{
  return streaming;
}

void console_poll(void)
{
  uint32_t now;

  lamp_hw_print_report();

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
