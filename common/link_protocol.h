/* Serial link between the control panel and the 767 motor control board.
 *
 * This file is the contract between the two boards. Both builds include it,
 * so a change here is a change on both sides: bump LINK_PROTOCOL_VERSION when
 * the meaning of an existing field changes.
 *
 * Wire: 3.3 V UART, 115200 baud, 8 data bits, no parity, 1 stop bit.
 *   Panel (NUCLEO-U575ZI-Q): USART3, PC10 = TX on CN8 pin 6, PC11 = RX on CN8 pin 8,
 *                            GND on CN8 pin 11 or 13.
 *   Cross the wires: panel TX to motor board RX, panel RX to motor board TX,
 *   and join the grounds.
 *
 * Frame:  0xA5 | type | len | payload[len] | crc8
 *   crc8 = CRC-8, polynomial 0x07, init 0x00, no reflection, over type, len
 *   and payload (link_crc8() below). Multi-byte fields are little-endian.
 *   len is at most LINK_MAX_PAYLOAD. A receiver ignores frame types it does
 *   not know, and extra payload bytes at the end of a type it knows, so either
 *   side can add messages and fields without breaking the other.
 *
 * Panel -> motor board
 *   0x10 PANEL_STATE  every 200 ms and at once on every change; also the heartbeat
 *        u8 version | u8 transport | i16 framing | u16 exposure | u8 flags | u8 fps_set
 *        flags: LINK_PANEL_TENSION       tension on: feed/take-up and dancer motors
 *                                        hold the film taut
 *               LINK_PANEL_PREVIEW_LAMP  dim preview lamp on (look at the frame, not
 *                                        for capture); the transport stands still
 *        fps_set:    the run speed the operator chose, in frames per second
 *                    (LINK_FPS_CHOICES). The motor board runs PLAY at this speed,
 *                    or as close below it as it can; TELEMETRY fps reports the real speed.
 *   0x11 STEP         one per press of a step key or button
 *        u8 seq | i8 frames (+1 forward, -1 back)
 *        seq counts up by one per STEP frame; a repeat of the last seq is a duplicate.
 *
 *   0x12 COUNTER_RESET  sent when the operator zeroes the frame counter
 *        u8 seq    counts up per reset; the panel sends each reset three times
 *                  (about 10 ms apart), so act on a seq only once.
 *        The motor board sets its frame counter to 0 at the current film
 *        position and carries on counting from there.
 *
 *   0x13 WIND         optional. The U575 panel does not send this today.
 *        u8 seq | u8 feed_wind | u8 takeup_wind
 *        wind: 0 = A (counterclockwise from the front during forward),
 *              1 = B (clockwise). Accepted only while the transport is
 *              stopped. A request while the film is moving is refused
 *              and answered with WIND_ACK accepted=0.
 *
 * Motor board -> panel
 *   0x80 TELEMETRY    about 10 times a second
 *        u8 version | u8 transport | u16 flags | i32 frame | u16 fps x100 | u8 panel_rx
 *        transport: what the transport is actually doing
 *        frame:     frame counter (signed, counts down in reverse)
 *        fps:       current speed in frames per second x 100 (0 when still)
 *        flags:     LINK_FLAG_* below; the panel shows them as lamps
 *        panel_rx:  count of good PANEL_STATE frames received, mod 256. It
 *                   proves the motor board still hears the panel: once the
 *                   panel has seen this byte, a count that stops changing for
 *                   LINK_LOSS_MS means the panel->motor wire is broken, and
 *                   the panel shows LINK LOST and latches STOP.
 *        Extra bytes, ignored by a receiver that only reads the 11-byte prefix:
 *        u8 feed_wind | u8 takeup_wind | u8 alm1 | u8 alm2 | u8 wind_refuse
 *        wind_refuse is 1 after a WIND request that arrived while moving.
 *
 *   0x81 WIND_ACK     reply to WIND
 *        u8 seq | u8 accepted | u8 feed_wind | u8 takeup_wind | u8 reason
 *        reason: 0 accepted, 1 transport moving, 2 bad wind value.
 *
 * Values
 *   transport: LINK_TRANSPORT_* below
 *   framing:   -500 .. +500 (framing down .. up, 0 = centred)
 *   exposure:  0 .. 1000 (0.0 .. 100.0 %)
 *
 * Rules both sides keep (the panel already does; the motor board must too)
 *   - The film moves only while tension is on and the preview lamp is off.
 *     Play, fast wind and STEP are ignored otherwise.
 *   - Tension going off, or the preview lamp going on, stops the transport.
 *   - Link loss: the panel treats no frame for 1 s as "no machine". The motor
 *     board should stop the transport when it has had no PANEL_STATE for 1 s.
 */
#ifndef LINK_PROTOCOL_H
#define LINK_PROTOCOL_H

#include <stdint.h>

#define LINK_PROTOCOL_VERSION 1
#define LINK_BAUD             115200
#define LINK_MAX_PAYLOAD      32
#define LINK_FPS_CHOICES      { 6, 12, 16, 18, 24 }   /* PANEL_STATE fps_set values */
#define LINK_FPS_DEFAULT      24
#define LINK_LOSS_MS          1000   /* no frame for this long = link lost */

#define LINK_SOF              0xA5

/* frame types */
#define LINK_PANEL_STATE      0x10
#define LINK_STEP             0x11
#define LINK_COUNTER_RESET    0x12
#define LINK_WIND             0x13
#define LINK_TELEMETRY        0x80
#define LINK_WIND_ACK         0x81

#define LINK_WIND_A           0u
#define LINK_WIND_B           1u
#define LINK_WIND_OK          0u
#define LINK_WIND_MOVING      1u
#define LINK_WIND_BAD         2u

/* PANEL_STATE flags */
#define LINK_PANEL_TENSION        0x01
#define LINK_PANEL_PREVIEW_LAMP   0x02

/* TELEMETRY flags */
#define LINK_FLAG_MOTOR       0x0001   /* transport motor turning                      */
#define LINK_FLAG_PREVIEW     0x0002   /* preview lamp on                              */
#define LINK_FLAG_TENSION     0x0004   /* film is under tension (confirms the request) */
#define LINK_FLAG_LIMIT       0x0008   /* framing at the end of its travel             */

enum
{
  LINK_TRANSPORT_STOP = 0,
  LINK_TRANSPORT_PAUSE = 1,
  LINK_TRANSPORT_PLAY = 2,
  LINK_TRANSPORT_PLAY_REV = 3,
  LINK_TRANSPORT_FAST_FWD = 4,
  LINK_TRANSPORT_FAST_REV = 5,
  LINK_TRANSPORT_COUNT = 6
};

/* CRC-8, polynomial 0x07, init 0: feed type, len, then each payload byte. */
static inline uint8_t link_crc8(uint8_t crc, uint8_t byte)
{
  crc ^= byte;
  for (int i = 0; i < 8; i++)
  {
    crc = (crc & 0x80u) ? (uint8_t)((crc << 1) ^ 0x07u) : (uint8_t)(crc << 1);
  }
  return crc;
}

#endif /* LINK_PROTOCOL_H */
