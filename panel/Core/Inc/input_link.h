/*
 * Adafruit seesaw I2C input boards on two I2C buses:
 *   left  bus: I2C3, PC0 = SCL (A5, CN9 pin 11),  PC1 = SDA (A4, CN9 pin 9)
 *   right bus: I2C4, PF14 = SCL (D4, CN10 pin 8), PF15 = SDA (D2, CN10 pin 12)
 *
 * The boards are found by type, not by fixed address: about once a second the
 * input task looks at 0x30..0x3F on each bus (every address the jumpers on
 * these boards can give) and asks each new board for its seesaw product number:
 *   product 4980        NeoKey 1x4 QT: four keys (pins 4..7), NeoPixels on pin 3.
 *   product 4991, 5880  I2C QT rotary encoder.
 *   anything else       ignored.
 * Each role stays with the board that took it until that board drops off, so
 * a board dropping off or being plugged in never renumbers another. Empty
 * roles are filled by bus:
 *   left bus:  NeoKey = keys 1..4,  encoder = dial A (framing)
 *   right bus: NeoKey = keys 5..8,  encoder = dial B (exposure)
 *   a second NeoKey on either bus = keys 9..12.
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

#define INPUT_BUSES          2
#define INPUT_MAX_KEY_BOARDS 3
#define INPUT_MAX_KEYS       (4 * INPUT_MAX_KEY_BOARDS)

/* present: bit0 at least one NeoKey, bit1 dial A, bit2 dial B,
 * bits 4..5 the number of NeoKey boards found */
#define INPUT_PRESENT_KEYS   0x01u
#define INPUT_PRESENT_DIAL_A 0x02u
#define INPUT_PRESENT_DIAL_B 0x04u
#define INPUT_KEY_BOARDS(p)  (((p) >> 4) & 0x3u)

#define SEESAW_PRODUCT_NEOKEY_1X4   4980u
#define SEESAW_PRODUCT_ENCODER      4991u   /* I2C QT rotary encoder          */
#define SEESAW_PRODUCT_ENCODER_PCB  5880u   /* rotary encoder PCB variant     */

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
  uint8_t  scan_count;     /*  90  addresses that answered, both buses                  */
  uint8_t  dial_addr[2];   /*  91  address of dial A, dial B (0 = none, +0x80 = right bus) */
  uint8_t  key_addr[INPUT_MAX_KEY_BOARDS]; /* 93  address of each NeoKey (+0x80 = right) */
  uint16_t product[32];    /*  96  seesaw product number at 0x30 + i, left bus 0..15,
                                   right bus 16..31 (0 = none)                           */
} input_link_t;            /* 160 bytes */

extern volatile input_link_t input_link;

void input_link_start(void);   /* call from MX_FREERTOS_Init(), after osKernelInitialize() */

#ifdef __cplusplus
}
#endif

#endif
