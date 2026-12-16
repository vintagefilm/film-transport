/* ILI9488 on the Riverdi RVA35HI-NUCLEO144A, 8-bit 8080 bus through the FMC.
 *
 * Wiring on NUCLEO-U575ZI-Q (Riverdi datasheet rev 1.1 + ST UM2861):
 *   DB0..DB7  PD14 PD15 PD0 PD1 PE7 PE8 PE9 PE10   FMC_D0..D7 (AF12)
 *   CS        PD7   FMC_NE1     WR  PD5  FMC_NWE    RD  PD4  FMC_NOE
 *   RS (D/C)  PE4   FMC_A20     RESET PE11 (GPIO)   Backlight PB8 (GPIO, high = on)
 */
#ifndef LCD_H
#define LCD_H

#include <stdint.h>

#define LCD_WIDTH   480
#define LCD_HEIGHT  320

/* RGB565 */
#define RGB565(r, g, b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))
#define COLOR_BLACK    0x0000
#define COLOR_WHITE    0xFFFF
#define COLOR_RED      0xF800
#define COLOR_GREEN    0x07E0
#define COLOR_BLUE     0x001F
#define COLOR_YELLOW   0xFFE0
#define COLOR_CYAN     0x07FF
#define COLOR_MAGENTA  0xF81F

/* What the board can tell us about the panel, readable over ST-LINK. */
typedef struct
{
  uint32_t magic;        /* 0x4C434421 ("LCD!") once lcd_init() has run   */
  uint32_t stage;        /* 1 io up, 2 id read, 3 panel init, 4 drawn       */
  uint8_t  id4[4];       /* RDID4 (0xD3): dummy, 0x00, 0x94, 0x88 expected  */
  uint8_t  madctl;       /* RDMADCTL (0x0B)                                 */
  uint8_t  pixfmt;       /* RDPIXFMT (0x0C)                                 */
  uint8_t  power;        /* RDDPM (0x0A): 0x9C = booster, sleep out, on     */
  uint8_t  reserved;
  uint8_t  px[8][3];     /* GRAM read-back, one pixel from each colour bar  */
  uint32_t seconds;      /* uptime counter shown on screen                  */
} lcd_diag_t;

extern volatile lcd_diag_t lcd_diag;

void     lcd_init(void);
void     lcd_fill_rect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color);
void     lcd_draw_string(uint16_t x, uint16_t y, const char *s, uint16_t fg, uint16_t bg, uint8_t scale);
void     lcd_read_pixel(uint16_t x, uint16_t y, uint8_t rgb[3]);
uint8_t  lcd_read_reg8(uint8_t cmd);

#endif /* LCD_H */
