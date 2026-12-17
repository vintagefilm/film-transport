/*
 * Adafruit seesaw I2C input boards on I2C3 (PC0 = SCL on A5, PC1 = SDA on A4).
 *
 * The boards are found by type, not by fixed address: about once a second the
 * input task looks at 0x30..0x3F (every address the jumpers on these boards can
 * give), asks each new board for its seesaw product number and sorts it in:
 *   product 4980        NeoKey 1x4 QT: four keys (pins 4..7), NeoPixels on pin 3.
 *                       Up to INPUT_MAX_KEY_BOARDS, lowest address = keys 1..4.
 *   any other product   treated as an I2C QT rotary encoder (4991, 5880):
 *                       lowest address = dial A, next = dial B.
 * A board that stops answering is dropped and picked up again when it is back,
 * so boards can be plugged in while it runs.
 *
 * The task polls them every 20 ms and fills input_link; the UI reads it from
 * Model::tick() and writes the colours it wants on the NeoPixels.
 */
#ifndef INPUT_LINK_H
#define INPUT_LINK_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define INPUT_MAX_KEY_BOARDS 3
#define INPUT_MAX_KEYS       (4 * INPUT_MAX_KEY_BOARDS)

/* present: bit0 at least one NeoKey, bit1 dial A, bit2 dial B,
 * bits 4..5 the number of NeoKey boards found */
#define INPUT_PRESENT_KEYS   0x01u
#define INPUT_PRESENT_DIAL_A 0x02u
#define INPUT_PRESENT_DIAL_B 0x04u
#define INPUT_KEY_BOARDS(p)  (((p) >> 4) & 0x3u)

#define SEESAW_PRODUCT_NEOKEY_1X4 4980u

/* Field offsets are fixed: verify.ps1 reads this over ST-LINK. */
typedef struct
{
  uint32_t magic;          /*   0  0x494E5054 ("INPT") once the task runs              */
  uint32_t polls;          /*   4  poll rounds done                                     */
  uint32_t i2c_errors;     /*   8  failed transfers                                     */
  uint8_t  present;        /*  12  see above                                            */
  uint8_t  dial_presses;   /*  13  latched knob presses, bit0 = dial A, bit1 = dial B   */
  uint8_t  debug_dial;     /*  14  write 1 or 2 over ST-LINK to "press" a dial knob     */
  uint8_t  debug_key;      /*  15  write 1..12 over ST-LINK to "press" a key            */
  uint16_t keys;           /*  16  keys held now, bit0 = key 1                          */
  uint16_t key_presses;    /*  18  latched presses, the UI clears the bits it handled   */
  int32_t  dial_pos[2];    /*  20  clockwise = up, one step per detent                  */
  uint32_t key_rgb[INPUT_MAX_KEYS]; /* 28  wanted NeoKey colours, 0xRRGGBB              */
  uint32_t dial_rgb[2];    /*  76  wanted encoder NeoPixel colours                      */
  uint32_t rgb_version;    /*  84  bump after changing key_rgb / dial_rgb               */
  int8_t   debug_turn_a;   /*  88  write a step count over ST-LINK to "turn" dial A     */
  int8_t   debug_turn_b;   /*  89  ... dial B                                           */
  uint8_t  scan_count;     /*  90  addresses 0x30..0x3F that answered                   */
  uint8_t  dial_addr[2];   /*  91  address of dial A, dial B (0 = none)                 */
  uint8_t  key_addr[INPUT_MAX_KEY_BOARDS]; /* 93  address of each NeoKey (0 = none)     */
  uint16_t product[16];    /*  96  seesaw product number seen at 0x30 + i (0 = none)    */
} input_link_t;            /* 128 bytes */

extern volatile input_link_t input_link;

void input_link_start(void);   /* call from MX_FREERTOS_Init(), after osKernelInitialize() */

#ifdef __cplusplus
}
#endif

#endif
