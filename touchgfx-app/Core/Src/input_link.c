/* Polls the Adafruit seesaw key and encoder boards on I2C3. See input_link.h. */
#include "main.h"
#include "cmsis_os2.h"
#include "input_link.h"

volatile input_link_t input_link;

static I2C_HandleTypeDef hi2c3;
static void i2c3_init(void);

/* seesaw registers */
#define SS_STATUS        0x00
#define SS_STATUS_HWID   0x01
#define SS_GPIO          0x01
#define SS_GPIO_DIRCLR   0x03
#define SS_GPIO_BULK     0x04
#define SS_GPIO_SET      0x05
#define SS_GPIO_PULLEN   0x0B
#define SS_NEOPIXEL      0x0E
#define SS_NEO_PIN       0x01
#define SS_NEO_SPEED     0x02
#define SS_NEO_LEN       0x03
#define SS_NEO_BUF       0x04
#define SS_NEO_SHOW      0x05
#define SS_ENCODER       0x11
#define SS_ENC_POSITION  0x30

#define ADDR_KEYS   0x30
#define ADDR_DIAL_A 0x36
#define ADDR_DIAL_B 0x37

#define KEY_MASK    (0xFu << 4)    /* NeoKey 1x4: keys on pins 4..7 */
#define KEY_NEO_PIN 3
#define DIAL_SW     (1u << 24)     /* encoder push switch */
#define DIAL_NEO_PIN 6

/* +1 or -1 per dial: which way turning clockwise counts. Flip one to reverse it. */
static const int8_t DIAL_DIR[2] = { +1, +1 };

/* A transfer failed. A missing board just NACKs; if the bus is left busy,
 * free it and start the peripheral again. */
static void i2c_failed(void)
{
  input_link.i2c_errors++;
  if (__HAL_I2C_GET_FLAG(&hi2c3, I2C_FLAG_BUSY) || hi2c3.State != HAL_I2C_STATE_READY)
  {
    HAL_I2C_DeInit(&hi2c3);
    i2c3_init();
  }
}

/* seesaw wants >= 250 us between the register write and the read, and
 * some breathing room between transfers. osDelay(2) is at least 1 ms. */
#define SS_GAP() osDelay(2)

static int ss_write(uint8_t addr, uint8_t base, uint8_t reg, const uint8_t *data, uint8_t n)
{
  uint8_t buf[2 + 16];
  buf[0] = base;
  buf[1] = reg;
  for (uint8_t i = 0; i < n; i++) buf[2 + i] = data[i];
  for (int attempt = 0; attempt < 2; attempt++)
  {
    if (HAL_I2C_Master_Transmit(&hi2c3, (uint16_t)(addr << 1), buf, (uint16_t)(2 + n), 20) == HAL_OK)
    {
      SS_GAP();
      return 0;
    }
    i2c_failed();
    SS_GAP();
  }
  return -1;
}

static int ss_read(uint8_t addr, uint8_t base, uint8_t reg, uint8_t *data, uint8_t n)
{
  uint8_t cmd[2] = { base, reg };
  for (int attempt = 0; attempt < 2; attempt++)
  {
    if (HAL_I2C_Master_Transmit(&hi2c3, (uint16_t)(addr << 1), cmd, 2, 20) == HAL_OK)
    {
      SS_GAP();
      if (HAL_I2C_Master_Receive(&hi2c3, (uint16_t)(addr << 1), data, n, 20) == HAL_OK)
      {
        return 0;
      }
    }
    i2c_failed();
    SS_GAP();
  }
  return -1;
}
static int ss_write32(uint8_t addr, uint8_t base, uint8_t reg, uint32_t v)
{
  uint8_t d[4] = { (uint8_t)(v >> 24), (uint8_t)(v >> 16), (uint8_t)(v >> 8), (uint8_t)v };
  return ss_write(addr, base, reg, d, 4);
}

static int ss_read32(uint8_t addr, uint8_t base, uint8_t reg, uint32_t *v)
{
  uint8_t d[4];
  if (ss_read(addr, base, reg, d, 4) != 0) return -1;
  *v = ((uint32_t)d[0] << 24) | ((uint32_t)d[1] << 16) | ((uint32_t)d[2] << 8) | d[3];
  return 0;
}

static int input_pins(uint8_t addr, uint32_t mask)
{
  if (ss_write32(addr, SS_GPIO, SS_GPIO_DIRCLR, mask)) return -1;
  if (ss_write32(addr, SS_GPIO, SS_GPIO_PULLEN, mask)) return -1;
  return ss_write32(addr, SS_GPIO, SS_GPIO_SET, mask);   /* pull up */
}

static int neo_setup(uint8_t addr, uint8_t pin, uint16_t bytes)
{
  uint8_t speed = 1;   /* 800 kHz */
  uint8_t len[2] = { (uint8_t)(bytes >> 8), (uint8_t)bytes };
  if (ss_write(addr, SS_NEOPIXEL, SS_NEO_SPEED, &speed, 1)) return -1;
  if (ss_write(addr, SS_NEOPIXEL, SS_NEO_LEN, len, 2)) return -1;
  return ss_write(addr, SS_NEOPIXEL, SS_NEO_PIN, &pin, 1);
}

static int neo_show(uint8_t addr, const volatile uint32_t *rgb, uint8_t count)
{
  /* Set the strip length again (cheap, and survives a board reset), then
   * write each pixel at its own buffer offset, then latch. */
  uint16_t bytes = (uint16_t)(3 * count);
  uint8_t len[2] = { (uint8_t)(bytes >> 8), (uint8_t)bytes };
  if (ss_write(addr, SS_NEOPIXEL, SS_NEO_LEN, len, 2)) return -1;
  for (uint8_t i = 0; i < count; i++)
  {
    uint32_t c = rgb[i];
    uint16_t off = (uint16_t)(3 * i);
    uint8_t d[5] = { (uint8_t)(off >> 8), (uint8_t)off,
                     (uint8_t)(c >> 8),     /* G */
                     (uint8_t)(c >> 16),    /* R */
                     (uint8_t)c };          /* B */
    if (ss_write(addr, SS_NEOPIXEL, SS_NEO_BUF, d, 5)) return -1;
  }
  return ss_write(addr, SS_NEOPIXEL, SS_NEO_SHOW, 0, 0);
}
static int probe(uint8_t addr, int slot)
{
  uint8_t id = 0;
  int r = ss_read(addr, SS_STATUS, SS_STATUS_HWID, &id, 1);
  input_link.hw_id[slot] = r == 0 ? id : 0;
  return r;
}

static void bus_scan(void)
{
  uint8_t n = 0;
  for (uint8_t a = 0x08; a < 0x78; a++)
  {
    if (HAL_I2C_IsDeviceReady(&hi2c3, (uint16_t)(a << 1), 1, 2) == HAL_OK)
    {
      if (n < sizeof(input_link.scan)) input_link.scan[n] = a;
      n++;
    }
  }
  input_link.scan_count = n;
  if (n == 0)
  {
    /* nothing answers: free the bus and start the peripheral again */
    HAL_I2C_DeInit(&hi2c3);
    i2c3_init();
  }
}

/* A reset in the middle of a transfer can leave a board holding SDA low.
 * Clock SCL by hand until it lets go, then send a STOP. */
static void bus_recover(void)
{
  GPIO_InitTypeDef gpio = {0};
  __HAL_RCC_GPIOC_CLK_ENABLE();
  HAL_GPIO_WritePin(GPIOC, GPIO_PIN_0 | GPIO_PIN_1, GPIO_PIN_SET);
  gpio.Pin = GPIO_PIN_0 | GPIO_PIN_1;
  gpio.Mode = GPIO_MODE_OUTPUT_OD;
  gpio.Pull = GPIO_PULLUP;
  gpio.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOC, &gpio);
  for (int i = 0; i < 18; i++)
  {
    HAL_GPIO_TogglePin(GPIOC, GPIO_PIN_0);   /* SCL */
    for (volatile int d = 0; d < 400; d++) {}
  }
  HAL_GPIO_WritePin(GPIOC, GPIO_PIN_0, GPIO_PIN_SET);
  HAL_GPIO_WritePin(GPIOC, GPIO_PIN_1, GPIO_PIN_RESET);   /* SDA low ... */
  for (volatile int d = 0; d < 400; d++) {}
  HAL_GPIO_WritePin(GPIOC, GPIO_PIN_1, GPIO_PIN_SET);     /* ... then high while SCL is high: STOP */
  for (volatile int d = 0; d < 400; d++) {}
}

static void i2c3_init(void)
{
  bus_recover();
  RCC_PeriphCLKInitTypeDef clk = {0};
  GPIO_InitTypeDef gpio = {0};

  clk.PeriphClockSelection = RCC_PERIPHCLK_I2C3;
  clk.I2c3ClockSelection = RCC_I2C3CLKSOURCE_PCLK3;
  HAL_RCCEx_PeriphCLKConfig(&clk);

  __HAL_RCC_GPIOC_CLK_ENABLE();
  gpio.Pin = GPIO_PIN_0 | GPIO_PIN_1;          /* PC0 = I2C3_SCL, PC1 = I2C3_SDA */
  gpio.Mode = GPIO_MODE_AF_OD;
  gpio.Pull = GPIO_PULLUP;                     /* the boards have 10k pull-ups as well */
  gpio.Speed = GPIO_SPEED_FREQ_LOW;
  gpio.Alternate = GPIO_AF4_I2C3;
  HAL_GPIO_Init(GPIOC, &gpio);
  __HAL_RCC_I2C3_CLK_ENABLE();

  hi2c3.Instance = I2C3;
  hi2c3.Init.Timing = 0x30909DEC;              /* 100 kHz from a 160 MHz kernel clock */
  hi2c3.Init.OwnAddress1 = 0;
  hi2c3.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
  hi2c3.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
  hi2c3.Init.OwnAddress2 = 0;
  hi2c3.Init.OwnAddress2Masks = I2C_OA2_NOMASK;
  hi2c3.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
  hi2c3.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
  HAL_I2C_Init(&hi2c3);
  HAL_I2CEx_ConfigAnalogFilter(&hi2c3, I2C_ANALOGFILTER_ENABLE);
}

static void apply_debug(void)
{
  uint8_t k = input_link.debug_key;
  if (k >= 1 && k <= 4)
  {
    input_link.key_presses |= (uint8_t)(1u << (k - 1));
    input_link.debug_key = 0;
  }
  int8_t t = input_link.debug_turn_a;
  if (t) { input_link.dial_pos[0] += t; input_link.debug_turn_a = 0; }
  t = input_link.debug_turn_b;
  if (t) { input_link.dial_pos[1] += t; input_link.debug_turn_b = 0; }
  uint8_t d = input_link.debug_dial;
  if (d == 1 || d == 2)
  {
    input_link.dial_presses |= (uint8_t)(1u << (d - 1));
    input_link.debug_dial = 0;
  }
}

static void input_task(void *arg)
{
  static const uint8_t dial_addr[2] = { ADDR_DIAL_A, ADDR_DIAL_B };
  uint8_t dial_sw_was[2] = { 0, 0 };
  uint8_t keys_was = 0;
  uint32_t shown_version[3] = { 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu };
  uint32_t round = 0;
  int32_t last_raw[2] = { 0, 0 };
  (void)arg;

  i2c3_init();
  input_link.magic = 0x494E5054UL;

  for (;;)
  {
    apply_debug();

    if ((round % 250) == 0)
    {
      bus_scan();   /* every 5 s, for diagnostics */
    }

    /* Look for missing boards about once a second. */
    if ((round % 50) == 0)
    {
      if (!(input_link.present & INPUT_PRESENT_KEYS) && probe(ADDR_KEYS, 0) == 0 &&
          input_pins(ADDR_KEYS, KEY_MASK) == 0 && neo_setup(ADDR_KEYS, KEY_NEO_PIN, 12) == 0)
      {
        input_link.present |= INPUT_PRESENT_KEYS;
        shown_version[0] = 0xFFFFFFFFu;
      }
      for (int i = 0; i < 2; i++)
      {
        uint8_t bit = (uint8_t)(INPUT_PRESENT_DIAL_A << i);
        uint32_t pos0;
        if (!(input_link.present & bit) && probe(dial_addr[i], 1 + i) == 0 &&
            input_pins(dial_addr[i], DIAL_SW) == 0 && neo_setup(dial_addr[i], DIAL_NEO_PIN, 3) == 0 &&
            ss_read32(dial_addr[i], SS_ENCODER, SS_ENC_POSITION, &pos0) == 0)
        {
          last_raw[i] = (int32_t)pos0;
          input_link.dial_raw[i] = (int32_t)pos0;
          input_link.present |= bit;
          shown_version[1 + i] = 0xFFFFFFFFu;
        }
      }
    }

    if (input_link.present & INPUT_PRESENT_KEYS)
    {
      uint32_t bulk;
      if (ss_read32(ADDR_KEYS, SS_GPIO, SS_GPIO_BULK, &bulk) == 0)
      {
        input_link.key_bulk = bulk;
        uint8_t keys = (uint8_t)((~bulk & KEY_MASK) >> 4);   /* pressed = low */
        input_link.key_presses |= (uint8_t)(keys & ~keys_was);
        input_link.keys = keys;
        keys_was = keys;
      }
      else
      {
        input_link.present &= (uint8_t)~INPUT_PRESENT_KEYS;
      }
    }

    for (int i = 0; i < 2; i++)
    {
      uint8_t bit = (uint8_t)(INPUT_PRESENT_DIAL_A << i);
      uint32_t raw, bulk;
      if (!(input_link.present & bit)) continue;
      if (ss_read32(dial_addr[i], SS_ENCODER, SS_ENC_POSITION, &raw) == 0 &&
          ss_read32(dial_addr[i], SS_GPIO, SS_GPIO_BULK, &bulk) == 0)
      {
        /* This board's encoder counts the other way round, so negate. */
        input_link.dial_pos[i] += DIAL_DIR[i] * ((int32_t)raw - last_raw[i]);
        last_raw[i] = (int32_t)raw;
        input_link.dial_raw[i] = (int32_t)raw;
        input_link.dial_bulk[i] = bulk;
        uint8_t sw = (bulk & DIAL_SW) ? 0 : 1;
        if (sw && !dial_sw_was[i]) input_link.dial_presses |= (uint8_t)(1u << i);
        dial_sw_was[i] = sw;
      }
      else
      {
        input_link.present &= (uint8_t)~bit;
      }
    }

    /* Push new NeoPixel colours. */
    uint32_t v = input_link.rgb_version;
    if ((input_link.present & INPUT_PRESENT_KEYS) && shown_version[0] != v &&
        neo_show(ADDR_KEYS, input_link.key_rgb, 4) == 0)
    {
      shown_version[0] = v;
    }
    for (int i = 0; i < 2; i++)
    {
      if ((input_link.present & (INPUT_PRESENT_DIAL_A << i)) && shown_version[1 + i] != v &&
          neo_show(dial_addr[i], &input_link.dial_rgb[i], 1) == 0)
      {
        shown_version[1 + i] = v;
      }
    }

    input_link.polls++;
    round++;
    osDelay(20);
  }
}

void input_link_start(void)
{
  static const osThreadAttr_t attr = {
    .name = "inputTask",
    .priority = (osPriority_t) osPriorityBelowNormal,
    .stack_size = 512 * 4
  };
  osThreadNew(input_task, NULL, &attr);
}
