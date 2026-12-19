/* The panel's side of the link to the 767 motor control board.
 *
 * The frame format, messages and rules are the shared contract in
 * common/link_protocol.h. This file adds the panel's own state, which the UI
 * writes and verify.ps1 reads over ST-LINK.
 *
 * The same frames also go out and come in on the ST-LINK virtual COM port
 * (USART1, PA9/PA10), so pc/machine-sim.ps1 on the PC can stand in for the
 * motor board.
 */
#ifndef MACHINE_LINK_H
#define MACHINE_LINK_H

#include <stdint.h>
#include "../../../common/link_protocol.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Short names used in the panel code. */
#define ML_PROTOCOL_VERSION   LINK_PROTOCOL_VERSION
#define ML_SOF                LINK_SOF
#define ML_PANEL_STATE        LINK_PANEL_STATE
#define ML_STEP               LINK_STEP
#define ML_COUNTER_RESET      LINK_COUNTER_RESET
#define ML_TELEMETRY          LINK_TELEMETRY
#define ML_PANEL_TENSION      LINK_PANEL_TENSION
#define ML_PANEL_PREVIEW_LAMP LINK_PANEL_PREVIEW_LAMP
#define ML_FLAG_MOTOR         LINK_FLAG_MOTOR
#define ML_FLAG_LAMP          LINK_FLAG_PREVIEW
#define ML_FLAG_TENSION       LINK_FLAG_TENSION
#define ML_FLAG_LIMIT         LINK_FLAG_LIMIT

enum
{
  TRANSPORT_STOP = LINK_TRANSPORT_STOP,
  TRANSPORT_PAUSE = LINK_TRANSPORT_PAUSE,
  TRANSPORT_PLAY = LINK_TRANSPORT_PLAY,
  TRANSPORT_PLAY_REV = LINK_TRANSPORT_PLAY_REV,
  TRANSPORT_FAST_FWD = LINK_TRANSPORT_FAST_FWD,
  TRANSPORT_FAST_REV = LINK_TRANSPORT_FAST_REV,
  TRANSPORT_COUNT = LINK_TRANSPORT_COUNT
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
  uint8_t  fps_set;          /* 52  run speed chosen on the screen, fps         */
  uint8_t  reset_request;    /* 53  set to 1 to send COUNTER_RESET              */
  uint8_t  panel_rx;         /* 54  last TELEMETRY panel_rx echo                */
  uint8_t  echo_seen;        /* 55  1 once a TELEMETRY carried panel_rx         */
  uint32_t echo_tick;        /* 56  HAL tick when panel_rx last changed         */
  uint32_t tx_drops;         /* 60  sends given up because a port stayed busy  */
} machine_link_t;            /* 64 bytes */

extern volatile machine_link_t machine_link;

void machine_link_init(void);       /* UARTs; call before the scheduler starts   */
void machine_link_start(void);      /* sender task; call when creating threads   */
void board_led_set(uint8_t index, uint8_t on);   /* 0 green, 1 blue, 2 red */

#ifdef __cplusplus
}
#endif

#endif /* MACHINE_LINK_H */
