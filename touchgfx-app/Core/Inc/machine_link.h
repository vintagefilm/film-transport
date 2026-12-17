/* Link between this control panel and the machine's STM32.
 *
 * Wire: USART3, 3.3 V logic, 115200 8N1.
 *   PC10 = TX (panel -> machine)  CN8 pin 6
 *   PC11 = RX (machine -> panel)  CN8 pin 8
 *   GND                           CN8 pin 11 or 13
 * Cross the wires: panel TX goes to machine RX, panel RX to machine TX.
 *
 * The same frames also go out and come in on the ST-LINK virtual COM port
 * (USART1, PA9/PA10), so pc/machine-sim.ps1 on the PC can stand in for the
 * machine while it does not exist yet.
 *
 * Frame:  0xA5 | type | len | payload[len] | crc8
 *   crc8 = CRC-8, polynomial 0x07, init 0x00, over type, len and payload.
 *   Multi-byte fields are little-endian. len is at most 32.
 *   A receiver ignores frame types it does not know, and extra payload bytes
 *   at the end of a known type, so both sides can grow without breaking.
 *
 * Panel -> machine
 *   0x10 PANEL_STATE  every 200 ms and on every change (also the heartbeat)
 *        u8 version (1) | u8 transport | i16 framing | u16 exposure | u8 flags
 *        flags bit 0: tension on (feed and dancer motors hold the film taut)
 *              bit 1: preview lamp on (dim lamp to look at the frame; transport stays still)
 *   0x11 STEP         one per press
 *        u8 seq | i8 frames (+1 forward, -1 back)
 * Machine -> panel
 *   0x80 TELEMETRY    about 10 times a second
 *        u8 version (1) | u8 transport | u16 flags | i32 frame | u16 fps x100
 *
 * transport: 0 stop, 1 pause, 2 play, 3 play reverse, 4 fast forward, 5 fast reverse
 * framing:   -500..+500 (framing down .. up, 0 = centred)
 * exposure:  0..1000 (0.0 .. 100.0 %)
 * TELEMETRY flags (shown as the lamps on the screen; more bits can be added):
 *   bit 0 MOTOR       transport motor turning
 *   bit 1 PREVIEW     preview lamp on
 *   bit 2 TENSION     film is under tension (the machine confirms the request)
 *   bit 3 LIMIT       framing at the end of its travel
 */
#ifndef MACHINE_LINK_H
#define MACHINE_LINK_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ML_PROTOCOL_VERSION 1

#define ML_SOF            0xA5
#define ML_PANEL_STATE    0x10
#define ML_STEP           0x11
#define ML_TELEMETRY      0x80

#define ML_PANEL_TENSION  0x01   /* PANEL_STATE flags */
#define ML_PANEL_PREVIEW_LAMP 0x02
#define ML_FLAG_MOTOR     0x0001   /* TELEMETRY flags */
#define ML_FLAG_LAMP      0x0002
#define ML_FLAG_TENSION   0x0004
#define ML_FLAG_LIMIT     0x0008

enum
{
  TRANSPORT_STOP = 0,
  TRANSPORT_PAUSE = 1,
  TRANSPORT_PLAY = 2,
  TRANSPORT_PLAY_REV = 3,
  TRANSPORT_FAST_FWD = 4,
  TRANSPORT_FAST_REV = 5,
  TRANSPORT_COUNT = 6
};

/* Field offsets are fixed: verify.ps1 reads this over ST-LINK. */
typedef struct
{
  uint32_t magic;            /*  0  0x4D4C4E4B ("MLNK") once running            */
  /* what the panel wants (written by the UI) */
  uint32_t panel_version;    /*  4  bumped by the UI on every change            */
  uint8_t  transport;        /*  8                                              */
  int8_t   step_request;     /*  9  steps waiting to be sent                    */
  int16_t  framing;          /* 10                                              */
  uint16_t exposure;         /* 12                                              */
  uint8_t  debug_action;     /* 14  write an action number over ST-LINK         */
  uint8_t  leds;             /* 15  board LEDs, bit0 LD1 .. bit2 LD3            */
  /* what the machine reports */
  uint32_t telemetry_count;  /* 16  good TELEMETRY frames                       */
  uint32_t last_rx_tick;     /* 20  HAL tick of the last good frame             */
  int32_t  frame;            /* 24                                              */
  uint16_t fps_x100;         /* 28                                              */
  uint16_t flags;            /* 30                                              */
  uint8_t  machine_transport;/* 32                                              */
  uint8_t  machine_version;  /* 33                                              */
  uint8_t  source;           /* 34  1 = machine wire (USART3), 2 = PC (USART1)  */
  uint8_t  panel_flags;      /* 35  ML_PANEL_* bits the panel sends             */
  /* counters */
  uint32_t tx_frames;        /* 36                                              */
  uint32_t rx_frames;        /* 40  any good frame                              */
  uint32_t rx_errors;        /* 44  bad CRC, overrun, noise                     */
  uint32_t ui_ticks;         /* 48  Model::tick() count                         */
} machine_link_t;

extern volatile machine_link_t machine_link;

void machine_link_init(void);       /* UARTs; call before the scheduler starts   */
void machine_link_start(void);      /* sender task; call when creating threads   */
void board_led_set(uint8_t index, uint8_t on);   /* 0 green, 1 blue, 2 red */

#ifdef __cplusplus
}
#endif

#endif /* MACHINE_LINK_H */
