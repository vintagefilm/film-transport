/* Live data from the PC over the ST-LINK virtual COM port (USART1, PA9/PA10,
 * 115200 8N1), and the LED switches used by the TouchGFX UI. */
#ifndef PC_LINK_H
#define PC_LINK_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
  uint32_t magic;       /* 0x50434C4B ("PCLK") once pc_link_init() has run   */
  uint32_t lines;       /* complete "S,..." lines received from the PC        */
  uint32_t last_tick;   /* HAL tick of the last good line                      */
  uint8_t  cpu, ram;    /* percent                                             */
  uint8_t  hh, mm, ss;  /* PC clock                                            */
  uint8_t  leds;        /* bit0 green LD1, bit1 blue LD2, bit2 red LD3         */
  uint8_t  debug_press; /* write 1..3 over ST-LINK to "press" a button         */
  uint8_t  reserved;
  uint32_t presses;     /* button presses handled by the UI (touch or debug)  */
  uint32_t ui_ticks;    /* Model::tick() count, proves the UI task is running */
} pc_link_t;

extern volatile pc_link_t pc_link;

void pc_link_init(void);
void board_led_set(uint8_t index, uint8_t on);   /* 0 green, 1 blue, 2 red */

#ifdef __cplusplus
}
#endif

#endif /* PC_LINK_H */
