/* ILI9488 driver for the Riverdi RVA35HI-NUCLEO144A on NUCLEO-U575ZI-Q.
 * 8-bit 8080 parallel bus driven by the FMC (bank 1, NE1). RS is FMC_A20, so
 * commands go to 0x60000000 and data to 0x60100000. Init sequence follows the
 * ILI9488 driver used in nikosgri/RVA35HI_NUCLEO_F767ZI for the same display. */
#include "main.h"
#include "lcd.h"

#define LCD_CMD   (*(volatile uint8_t *)0x60000000UL)
#define LCD_DATA  (*(volatile uint8_t *)0x60100000UL)

#define RESET_PORT GPIOE
#define RESET_PIN  GPIO_PIN_11
#define BL_PORT    GPIOB
#define BL_PIN     GPIO_PIN_8

/* Landscape, 480 x 320: row/column exchange (MV), RGB order. */
#define MADCTL_LANDSCAPE 0x20

volatile lcd_diag_t lcd_diag;
static SRAM_HandleTypeDef hsram;

/* ---------------------------------------------------------------- low level */

static void write_cmd(uint8_t cmd, const uint8_t *data, uint32_t n)
{
  LCD_CMD = cmd;
  for (uint32_t i = 0; i < n; i++) LCD_DATA = data[i];
  __DSB();
}

static void read_cmd(uint8_t cmd, uint8_t *out, uint32_t n)
{
  LCD_CMD = cmd;
  __DSB();
  for (uint32_t i = 0; i < n; i++) out[i] = LCD_DATA;
}

uint8_t lcd_read_reg8(uint8_t cmd)
{
  uint8_t b[2];
  read_cmd(cmd, b, 2);   /* first byte is a dummy read */
  return b[1];
}

static void set_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1)
{
  uint8_t c[4] = { x0 >> 8, x0 & 0xFF, x1 >> 8, x1 & 0xFF };
  uint8_t p[4] = { y0 >> 8, y0 & 0xFF, y1 >> 8, y1 & 0xFF };
  write_cmd(0x2A, c, 4);
  write_cmd(0x2B, p, 4);
}

/* ------------------------------------------------------------------- set-up */

static void mpu_config(void)
{
  /* FMC bank 1 as Device memory, so every bus access happens once and in order. */
  MPU_Attributes_InitTypeDef attr = { .Number = MPU_ATTRIBUTES_NUMBER0, .Attributes = MPU_DEVICE_NGNRNE };
  MPU_Region_InitTypeDef region = {
    .Enable = MPU_REGION_ENABLE, .Number = MPU_REGION_NUMBER0,
    .BaseAddress = 0x60000000UL, .LimitAddress = 0x6FFFFFFFUL,
    .AttributesIndex = MPU_ATTRIBUTES_NUMBER0, .AccessPermission = MPU_REGION_ALL_RW,
    .DisableExec = MPU_INSTRUCTION_ACCESS_DISABLE, .IsShareable = MPU_ACCESS_NOT_SHAREABLE,
  };
  HAL_MPU_Disable();
  HAL_MPU_ConfigMemoryAttributes(&attr);
  HAL_MPU_ConfigRegion(&region);
  HAL_MPU_Enable(MPU_PRIVILEGED_DEFAULT);
}

static void gpio_config(void)
{
  __HAL_RCC_GPIOB_CLK_ENABLE();
  __HAL_RCC_GPIOD_CLK_ENABLE();
  __HAL_RCC_GPIOE_CLK_ENABLE();

  GPIO_InitTypeDef g = {0};
  g.Mode = GPIO_MODE_AF_PP;
  g.Pull = GPIO_NOPULL;
  g.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
  g.Alternate = GPIO_AF12_FMC;
  g.Pin = GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_4 | GPIO_PIN_5 | GPIO_PIN_7 | GPIO_PIN_14 | GPIO_PIN_15;
  HAL_GPIO_Init(GPIOD, &g);
  g.Pin = GPIO_PIN_4 | GPIO_PIN_7 | GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10;
  HAL_GPIO_Init(GPIOE, &g);

  g.Mode = GPIO_MODE_OUTPUT_PP;
  g.Speed = GPIO_SPEED_FREQ_LOW;
  g.Alternate = 0;
  HAL_GPIO_WritePin(RESET_PORT, RESET_PIN, GPIO_PIN_SET);
  g.Pin = RESET_PIN;
  HAL_GPIO_Init(RESET_PORT, &g);
  HAL_GPIO_WritePin(BL_PORT, BL_PIN, GPIO_PIN_RESET);
  g.Pin = BL_PIN;
  HAL_GPIO_Init(BL_PORT, &g);
}

static void fmc_config(void)
{
  FMC_NORSRAM_TimingTypeDef rd = {0}, wr = {0};

  __HAL_RCC_FMC_CLK_ENABLE();

  hsram.Instance = FMC_NORSRAM_DEVICE;
  hsram.Extended = FMC_NORSRAM_EXTENDED_DEVICE;
  hsram.Init.NSBank = FMC_NORSRAM_BANK1;
  hsram.Init.DataAddressMux = FMC_DATA_ADDRESS_MUX_DISABLE;
  hsram.Init.MemoryType = FMC_MEMORY_TYPE_SRAM;
  hsram.Init.MemoryDataWidth = FMC_NORSRAM_MEM_BUS_WIDTH_8;
  hsram.Init.BurstAccessMode = FMC_BURST_ACCESS_MODE_DISABLE;
  hsram.Init.WaitSignalPolarity = FMC_WAIT_SIGNAL_POLARITY_LOW;
  hsram.Init.WaitSignalActive = FMC_WAIT_TIMING_BEFORE_WS;
  hsram.Init.WriteOperation = FMC_WRITE_OPERATION_ENABLE;
  hsram.Init.WaitSignal = FMC_WAIT_SIGNAL_DISABLE;
  hsram.Init.ExtendedMode = FMC_EXTENDED_MODE_ENABLE;
  hsram.Init.AsynchronousWait = FMC_ASYNCHRONOUS_WAIT_DISABLE;
  hsram.Init.WriteBurst = FMC_WRITE_BURST_DISABLE;
  hsram.Init.ContinuousClock = FMC_CONTINUOUS_CLOCK_SYNC_ONLY;
  hsram.Init.WriteFifo = FMC_WRITE_FIFO_DISABLE;
  hsram.Init.PageSize = FMC_PAGE_SIZE_NONE;
  hsram.Init.NBLSetupTime = 0;
  hsram.Init.MaxChipSelectPulse = DISABLE;
  hsram.Init.MaxChipSelectPulseTime = 1;

  /* HCLK = 160 MHz (6.25 ns). Reads are slow on the ILI9488 (RD low >= 160 ns
     for GRAM), writes are fast (WR low >= 15 ns, cycle >= 66 ns). */
  rd.AddressSetupTime = 15;
  rd.AddressHoldTime = 1;
  rd.DataSetupTime = 60;
  rd.DataHoldTime = 0;
  rd.BusTurnAroundDuration = 4;
  rd.CLKDivision = 2;
  rd.DataLatency = 2;
  rd.AccessMode = FMC_ACCESS_MODE_A;

  wr.AddressSetupTime = 4;
  wr.AddressHoldTime = 1;
  wr.DataSetupTime = 8;
  wr.DataHoldTime = 0;
  wr.BusTurnAroundDuration = 1;
  wr.CLKDivision = 2;
  wr.DataLatency = 2;
  wr.AccessMode = FMC_ACCESS_MODE_A;

  if (HAL_SRAM_Init(&hsram, &rd, &wr) != HAL_OK) Error_Handler();
}

void lcd_init(void)
{
  lcd_diag.magic = 0x4C434421UL;

  mpu_config();
  gpio_config();
  fmc_config();
  lcd_diag.stage = 1;

  /* Hardware reset */
  HAL_GPIO_WritePin(RESET_PORT, RESET_PIN, GPIO_PIN_RESET);
  HAL_Delay(20);
  HAL_GPIO_WritePin(RESET_PORT, RESET_PIN, GPIO_PIN_SET);
  HAL_Delay(120);

  uint8_t id[4];
  read_cmd(0xD3, id, 4);
  for (int i = 0; i < 4; i++) lcd_diag.id4[i] = id[i];
  lcd_diag.stage = 2;

  write_cmd(0x01, 0, 0);                                    /* software reset */
  HAL_Delay(120);
  write_cmd(0xE0, (const uint8_t *)"\x00\x01\x02\x04\x14\x09\x3F\x57\x4D\x05\x0B\x09\x1A\x1D\x0F", 15);
  write_cmd(0xE1, (const uint8_t *)"\x00\x1D\x20\x02\x0E\x03\x35\x12\x47\x02\x0D\x0C\x38\x39\x0F", 15);
  write_cmd(0xC0, (const uint8_t *)"\x17\x15", 2);          /* power control 1 */
  write_cmd(0xC1, (const uint8_t *)"\x41", 1);              /* power control 2 */
  write_cmd(0xC5, (const uint8_t *)"\x00\x12\x80", 3);      /* VCOM */
  write_cmd(0x3A, (const uint8_t *)"\x55", 1);              /* 16 bpp (RGB565) */
  write_cmd(0xB0, (const uint8_t *)"\x80", 1);              /* interface mode */
  write_cmd(0xB1, (const uint8_t *)"\xA0", 1);              /* frame rate 60 Hz */
  write_cmd(0xB4, (const uint8_t *)"\x02", 1);              /* 2-dot inversion */
  write_cmd(0xB6, (const uint8_t *)"\x02\x02", 2);          /* display function */
  write_cmd(0xE9, (const uint8_t *)"\x01", 1);              /* image function */
  write_cmd(0xF7, (const uint8_t *)"\xA9\x51\x2C\x82", 4);  /* adjust control 3 */
  write_cmd(0x11, 0, 0);                                    /* sleep out */
  HAL_Delay(120);
  const uint8_t mad = MADCTL_LANDSCAPE;
  write_cmd(0x36, &mad, 1);
  lcd_fill_rect(0, 0, LCD_WIDTH, LCD_HEIGHT, COLOR_BLACK);
  write_cmd(0x29, 0, 0);                                    /* display on */
  HAL_Delay(10);

  HAL_GPIO_WritePin(BL_PORT, BL_PIN, GPIO_PIN_SET);         /* backlight on */

  lcd_diag.madctl = lcd_read_reg8(0x0B);
  lcd_diag.pixfmt = lcd_read_reg8(0x0C);
  lcd_diag.power  = lcd_read_reg8(0x0A);
  lcd_diag.stage = 3;
}

/* ------------------------------------------------------------------ drawing */

void lcd_fill_rect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color)
{
  if (w == 0 || h == 0) return;
  set_window(x, y, x + w - 1, y + h - 1);
  uint8_t hi = color >> 8, lo = color & 0xFF;
  uint32_t n = (uint32_t)w * h;
  LCD_CMD = 0x2C;
  while (n--) { LCD_DATA = hi; LCD_DATA = lo; }
  __DSB();
}

void lcd_read_pixel(uint16_t x, uint16_t y, uint8_t rgb[3])
{
  uint8_t b[4];
  write_cmd(0x3A, (const uint8_t *)"\x66", 1);   /* GRAM reads come back as 18 bpp */
  set_window(x, y, x, y);
  read_cmd(0x2E, b, 4);                          /* dummy, R, G, B (6 bits, left aligned) */
  write_cmd(0x3A, (const uint8_t *)"\x55", 1);
  rgb[0] = b[1]; rgb[1] = b[2]; rgb[2] = b[3];
}

/* Classic 5x7 font, ASCII 0x20..0x7E, one byte per column, LSB at the top. */
static const uint8_t font5x7[95][5] = {
  {0x00,0x00,0x00,0x00,0x00},{0x00,0x00,0x5F,0x00,0x00},{0x00,0x07,0x00,0x07,0x00},{0x14,0x7F,0x14,0x7F,0x14},
  {0x24,0x2A,0x7F,0x2A,0x12},{0x23,0x13,0x08,0x64,0x62},{0x36,0x49,0x56,0x20,0x50},{0x00,0x08,0x07,0x03,0x00},
  {0x00,0x1C,0x22,0x41,0x00},{0x00,0x41,0x22,0x1C,0x00},{0x2A,0x1C,0x7F,0x1C,0x2A},{0x08,0x08,0x3E,0x08,0x08},
  {0x00,0x80,0x70,0x30,0x00},{0x08,0x08,0x08,0x08,0x08},{0x00,0x00,0x60,0x60,0x00},{0x20,0x10,0x08,0x04,0x02},
  {0x3E,0x51,0x49,0x45,0x3E},{0x00,0x42,0x7F,0x40,0x00},{0x72,0x49,0x49,0x49,0x46},{0x21,0x41,0x49,0x4D,0x33},
  {0x18,0x14,0x12,0x7F,0x10},{0x27,0x45,0x45,0x45,0x39},{0x3C,0x4A,0x49,0x49,0x31},{0x41,0x21,0x11,0x09,0x07},
  {0x36,0x49,0x49,0x49,0x36},{0x46,0x49,0x49,0x29,0x1E},{0x00,0x00,0x14,0x00,0x00},{0x00,0x40,0x34,0x00,0x00},
  {0x00,0x08,0x14,0x22,0x41},{0x14,0x14,0x14,0x14,0x14},{0x00,0x41,0x22,0x14,0x08},{0x02,0x01,0x59,0x09,0x06},
  {0x3E,0x41,0x5D,0x59,0x4E},{0x7C,0x12,0x11,0x12,0x7C},{0x7F,0x49,0x49,0x49,0x36},{0x3E,0x41,0x41,0x41,0x22},
  {0x7F,0x41,0x41,0x41,0x3E},{0x7F,0x49,0x49,0x49,0x41},{0x7F,0x09,0x09,0x09,0x01},{0x3E,0x41,0x41,0x51,0x73},
  {0x7F,0x08,0x08,0x08,0x7F},{0x00,0x41,0x7F,0x41,0x00},{0x20,0x40,0x41,0x3F,0x01},{0x7F,0x08,0x14,0x22,0x41},
  {0x7F,0x40,0x40,0x40,0x40},{0x7F,0x02,0x1C,0x02,0x7F},{0x7F,0x04,0x08,0x10,0x7F},{0x3E,0x41,0x41,0x41,0x3E},
  {0x7F,0x09,0x09,0x09,0x06},{0x3E,0x41,0x51,0x21,0x5E},{0x7F,0x09,0x19,0x29,0x46},{0x26,0x49,0x49,0x49,0x32},
  {0x03,0x01,0x7F,0x01,0x03},{0x3F,0x40,0x40,0x40,0x3F},{0x1F,0x20,0x40,0x20,0x1F},{0x3F,0x40,0x38,0x40,0x3F},
  {0x63,0x14,0x08,0x14,0x63},{0x03,0x04,0x78,0x04,0x03},{0x61,0x59,0x49,0x4D,0x43},{0x00,0x7F,0x41,0x41,0x41},
  {0x02,0x04,0x08,0x10,0x20},{0x00,0x41,0x41,0x41,0x7F},{0x04,0x02,0x01,0x02,0x04},{0x40,0x40,0x40,0x40,0x40},
  {0x00,0x03,0x07,0x08,0x00},{0x20,0x54,0x54,0x78,0x40},{0x7F,0x28,0x44,0x44,0x38},{0x38,0x44,0x44,0x44,0x28},
  {0x38,0x44,0x44,0x28,0x7F},{0x38,0x54,0x54,0x54,0x18},{0x00,0x08,0x7E,0x09,0x02},{0x18,0xA4,0xA4,0x9C,0x78},
  {0x7F,0x08,0x04,0x04,0x78},{0x00,0x44,0x7D,0x40,0x00},{0x20,0x40,0x40,0x3D,0x00},{0x7F,0x10,0x28,0x44,0x00},
  {0x00,0x41,0x7F,0x40,0x00},{0x7C,0x04,0x78,0x04,0x78},{0x7C,0x08,0x04,0x04,0x78},{0x38,0x44,0x44,0x44,0x38},
  {0xFC,0x18,0x24,0x24,0x18},{0x18,0x24,0x24,0x18,0xFC},{0x7C,0x08,0x04,0x04,0x08},{0x48,0x54,0x54,0x54,0x24},
  {0x04,0x04,0x3F,0x44,0x24},{0x3C,0x40,0x40,0x20,0x7C},{0x1C,0x20,0x40,0x20,0x1C},{0x3C,0x40,0x30,0x40,0x3C},
  {0x44,0x28,0x10,0x28,0x44},{0x4C,0x90,0x90,0x90,0x7C},{0x44,0x64,0x54,0x4C,0x44},{0x00,0x08,0x36,0x41,0x00},
  {0x00,0x00,0x77,0x00,0x00},{0x00,0x41,0x36,0x08,0x00},{0x02,0x01,0x02,0x04,0x02},
};

/* Draws one character cell (6 x 8 at scale 1, including a 1-column gap). */
static void draw_char(uint16_t x, uint16_t y, char c, uint16_t fg, uint16_t bg, uint8_t s)
{
  if (c < 0x20 || c > 0x7E) c = '?';
  const uint8_t *g = font5x7[c - 0x20];
  uint16_t w = 6 * s, h = 8 * s;
  set_window(x, y, x + w - 1, y + h - 1);
  LCD_CMD = 0x2C;
  for (uint16_t row = 0; row < h; row++)
  {
    uint8_t bit = 1u << (row / s);
    for (uint16_t col = 0; col < w; col++)
    {
      uint8_t cidx = col / s;
      uint16_t px = (cidx < 5 && (g[cidx] & bit)) ? fg : bg;
      LCD_DATA = px >> 8;
      LCD_DATA = px & 0xFF;
    }
  }
  __DSB();
}

void lcd_draw_string(uint16_t x, uint16_t y, const char *s, uint16_t fg, uint16_t bg, uint8_t scale)
{
  while (*s && x + 6 * scale <= LCD_WIDTH)
  {
    draw_char(x, y, *s++, fg, bg, scale);
    x += 6 * scale;
  }
}
