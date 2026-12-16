/*
 * Adafruit seesaw I2C input boards on I2C3 (PC0 = SCL on A5, PC1 = SDA on A4):
 *   0x30  NeoKey 1x4 QT (product 4980): four keys on seesaw pins 4..7, NeoPixels on pin 3
 *   0x36  I2C QT rotary encoder (product 5880), "dial A"
 *   0x37  I2C QT rotary encoder (product 5880) with A0 bridged, "dial B"
 * A FreeRTOS task polls them every 20 ms and fills input_link; the UI reads it
 * from Model::tick() and writes the colours it wants on the NeoPixels.
 */
#ifndef INPUT_LINK_H
#define INPUT_LINK_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define INPUT_PRESENT_KEYS   0x01u
#define INPUT_PRESENT_DIAL_A 0x02u
#define INPUT_PRESENT_DIAL_B 0x04u

typedef struct
{
  uint32_t magic;          /* 0x494E5054 ("INPT") once the task runs                  */
  uint32_t polls;          /* poll rounds done                                         */
  uint32_t i2c_errors;     /* failed transfers (a missing board counts here)           */
  uint8_t  present;        /* INPUT_PRESENT_* bits                                     */
  uint8_t  keys;           /* keys held now, bit0 = key 1                              */
  uint8_t  key_presses;    /* latched presses, the UI clears the bits it handled       */
  uint8_t  dial_presses;   /* latched knob presses, bit0 = dial A, bit1 = dial B       */
  int32_t  dial_pos[2];    /* clockwise = up, one step per detent                      */
  uint32_t key_rgb[4];     /* wanted NeoKey colours, 0xRRGGBB                          */
  uint32_t dial_rgb[2];    /* wanted encoder NeoPixel colours                          */
  uint32_t rgb_version;    /* bump after changing key_rgb / dial_rgb                   */
  uint8_t  debug_key;      /* write 1..4 over ST-LINK to "press" a key                 */
  int8_t   debug_turn_a;   /* write a step count over ST-LINK to "turn" dial A         */
  int8_t   debug_turn_b;   /* ... dial B                                               */
  uint8_t  debug_dial;     /* write 1 or 2 to "press" a dial knob                      */
  /* diagnostics, read over ST-LINK */
  uint8_t  hw_id[3];       /* seesaw HW_ID of keys, dial A, dial B (0 = not found)     */
  uint8_t  scan_count;     /* addresses that answered in the last bus scan             */
  int32_t  dial_raw[2];    /* encoder POSITION register as last read                   */
  uint32_t dial_bulk[2];   /* GPIO bulk of each encoder                                */
  uint32_t key_bulk;       /* GPIO bulk of the NeoKey                                  */
  uint8_t  scan[16];       /* first addresses that answered the bus scan               */
} input_link_t;

extern volatile input_link_t input_link;

void input_link_start(void);   /* call from MX_FREERTOS_Init(), after osKernelInitialize() */

#ifdef __cplusplus
}
#endif

#endif
