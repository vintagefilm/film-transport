/* Binary frames for common/link_protocol.h.
 *
 * The parser is byte-at-a-time so a UART IRQ (or a host test) can feed it
 * in any chunk size. Unknown types come out as frames; the motor controller
 * ignores them. A bad CRC or an illegal length drops that attempt and hunts
 * for the next 0xA5, so a noise burst cannot wedge the stream.
 */
#ifndef LINK_FRAME_H
#define LINK_FRAME_H

#include "../../common/link_protocol.h"

#include <stdint.h>

typedef struct {
  uint8_t state;
  uint8_t type;
  uint8_t len;
  uint8_t pos;
  uint8_t crc;
  uint8_t payload[LINK_MAX_PAYLOAD];
} link_parser_t;

typedef struct {
  uint8_t type;
  uint8_t len;
  uint8_t payload[LINK_MAX_PAYLOAD];
} link_frame_t;

typedef struct {
  uint8_t version;
  uint8_t transport;
  int16_t framing;
  uint16_t exposure;
  uint8_t flags;
  uint8_t fps_set;
} link_panel_state_t;

void link_parser_init(link_parser_t *p);

/* 1 when a CRC-good frame is written to out. The frame may be of a type
 * the caller does not know. 0 when this byte did not finish a frame. */
int link_parser_byte(link_parser_t *p, uint8_t byte, link_frame_t *out);

/* Bytes written, or 0 if it does not fit. len may be 0. */
uint8_t link_frame_encode(uint8_t type, const uint8_t *payload, uint8_t len,
                          uint8_t *dst, uint8_t dst_cap);

/* 0 on success. Needs the 8-byte prefix; extra payload bytes are ignored.
 * fps_set is the raw byte — the controller maps it onto LINK_FPS_CHOICES. */
int link_decode_panel_state(const link_frame_t *f, link_panel_state_t *out);

/* 0 on success. frames is the raw int8 (the controller checks ±1..±100). */
int link_decode_step(const link_frame_t *f, uint8_t *seq, int8_t *frames);

/* 0 on success. seq is the raw byte; a repeat of the last seq is one reset. */
int link_decode_counter_reset(const link_frame_t *f, uint8_t *seq);

#endif /* LINK_FRAME_H */
