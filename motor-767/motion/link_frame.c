#include "link_frame.h"

enum {
  LP_SOF = 0,
  LP_TYPE,
  LP_LEN,
  LP_PAYLOAD,
  LP_CRC
};

void link_parser_init(link_parser_t *p)
{
  p->state = LP_SOF;
  p->type = 0u;
  p->len = 0u;
  p->pos = 0u;
  p->crc = 0u;
}

static int finish_crc(link_parser_t *p, uint8_t byte, link_frame_t *out)
{
  uint8_t i;

  if (byte != p->crc) {
    /* The failed byte might itself be the next start. */
    if (byte == LINK_SOF) {
      p->state = LP_TYPE;
    } else {
      p->state = LP_SOF;
    }
    return 0;
  }

  out->type = p->type;
  out->len = p->len;
  for (i = 0; i < p->len; i++) {
    out->payload[i] = p->payload[i];
  }
  p->state = LP_SOF;
  return 1;
}

int link_parser_byte(link_parser_t *p, uint8_t byte, link_frame_t *out)
{
  switch (p->state) {
  case LP_SOF:
    if (byte == LINK_SOF) {
      p->state = LP_TYPE;
    }
    return 0;

  case LP_TYPE:
    p->type = byte;
    p->crc = link_crc8(0u, byte);
    p->state = LP_LEN;
    return 0;

  case LP_LEN:
    if (byte > LINK_MAX_PAYLOAD) {
      p->state = (byte == LINK_SOF) ? LP_TYPE : LP_SOF;
      return 0;
    }
    p->len = byte;
    p->pos = 0u;
    p->crc = link_crc8(p->crc, byte);
    p->state = (byte == 0u) ? LP_CRC : LP_PAYLOAD;
    return 0;

  case LP_PAYLOAD:
    p->payload[p->pos++] = byte;
    p->crc = link_crc8(p->crc, byte);
    if (p->pos >= p->len) {
      p->state = LP_CRC;
    }
    return 0;

  default:
    return finish_crc(p, byte, out);
  }
}

uint8_t link_frame_encode(uint8_t type, const uint8_t *payload, uint8_t len,
                          uint8_t *dst, uint8_t dst_cap)
{
  uint8_t crc;
  uint8_t i;

  if (dst == 0 || len > LINK_MAX_PAYLOAD) {
    return 0u;
  }
  if ((unsigned)len + 4u > dst_cap) {
    return 0u;
  }

  dst[0] = LINK_SOF;
  dst[1] = type;
  dst[2] = len;
  crc = link_crc8(0u, type);
  crc = link_crc8(crc, len);
  for (i = 0; i < len; i++) {
    uint8_t b = (payload != 0) ? payload[i] : 0u;
    dst[3u + i] = b;
    crc = link_crc8(crc, b);
  }
  dst[3u + len] = crc;
  return (uint8_t)(len + 4u);
}

static int16_t get_i16(const uint8_t *p)
{
  return (int16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint16_t get_u16(const uint8_t *p)
{
  return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

int link_decode_panel_state(const link_frame_t *f, link_panel_state_t *out)
{
  int32_t framing;
  uint16_t exposure;

  if (f == 0 || out == 0 || f->type != LINK_PANEL_STATE || f->len < 8u) {
    return -1;
  }

  out->version = f->payload[0];
  out->transport = f->payload[1];
  framing = get_i16(f->payload + 2);
  exposure = get_u16(f->payload + 4);
  if (framing > 500) {
    framing = 500;
  } else if (framing < -500) {
    framing = -500;
  }
  if (exposure > 1000u) {
    exposure = 1000u;
  }
  out->framing = (int16_t)framing;
  out->exposure = exposure;
  out->flags = f->payload[6];
  out->fps_set = f->payload[7];
  return 0;
}

int link_decode_step(const link_frame_t *f, uint8_t *seq, int8_t *frames)
{
  if (f == 0 || seq == 0 || frames == 0 || f->type != LINK_STEP || f->len < 2u) {
    return -1;
  }
  *seq = f->payload[0];
  *frames = (int8_t)f->payload[1];
  return 0;
}

int link_decode_counter_reset(const link_frame_t *f, uint8_t *seq)
{
  if (f == 0 || seq == 0 || f->type != LINK_COUNTER_RESET || f->len < 1u) {
    return -1;
  }
  *seq = f->payload[0];
  return 0;
}
