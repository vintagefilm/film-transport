/* Serial link to the machine's STM32 (USART3) and to the PC simulator over the
 * ST-LINK virtual COM port (USART1). The frame format and the messages are the
 * shared contract in common/link_protocol.h.
 *
 * Receiving: HAL_UART_Receive_IT one byte at a time on each port, fed to a
 * small frame parser per port from HAL_UART_RxCpltCallback. Sending: the link
 * task gathers the frames due in each 10 ms round and hands them to
 * HAL_UART_Transmit_IT on both ports at once, so a frame is never cut short.
 * The same task feeds the independent watchdog while the UI is running. */
#include "main.h"
#include "cmsis_os2.h"
#include "machine_link.h"

volatile machine_link_t machine_link;

static UART_HandleTypeDef huart1;   /* ST-LINK VCP, PA9 TX / PA10 RX  */
static UART_HandleTypeDef huart3;   /* machine wire, PC10 TX / PC11 RX */
static IWDG_HandleTypeDef hiwdg;

#define ML_MAX_PAYLOAD LINK_MAX_PAYLOAD
#define STATE_PERIOD_MS 200
#define LINK_PORT_MACHINE 1
#define LINK_PORT_PC 2
#define INTERBYTE_MS 5          /* a gap this long inside a frame drops it      */
#define TX_WAIT_MS 10           /* longest wait for the previous round to go out */
#define UI_STALL_MS 1000        /* UI not ticking this long: let the watchdog bite */
#define BOOT_GRACE_MS 15000     /* time the UI gets to start ticking after reset */

#define crc8_update link_crc8

/* ------------------------------------------------------------- receiving */

typedef struct
{
  uint8_t state;     /* 0 wait SOF, 1 type, 2 len, 3 payload, 4 crc */
  uint8_t type;
  uint8_t len;
  uint8_t pos;
  uint8_t crc;
  uint32_t last_tick;
  uint8_t payload[ML_MAX_PAYLOAD];
} parser_t;

static parser_t parser[2];
static uint8_t rx_byte[2];

static uint16_t get_u16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static int32_t get_i32(const uint8_t *p)
{
  return (int32_t)((uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24));
}

static uint8_t wire_seen;       /* the motor board's wire has carried a good frame */
static uint32_t wire_rx_tick;   /* ... and when it last did */

static UART_HandleTypeDef *port_uart(uint8_t port)
{
  return port == LINK_PORT_MACHINE ? &huart3 : &huart1;
}

static uint8_t uart_port(const UART_HandleTypeDef *h)
{
  if (h == &huart3) return LINK_PORT_MACHINE;
  if (h == &huart1) return LINK_PORT_PC;
  return 0;
}

static void handle_frame(uint8_t port, uint8_t type, const uint8_t *p, uint8_t len)
{
  uint32_t now = HAL_GetTick();
  machine_link.rx_frames++;
  /* The real motor board wins: while it has spoken in the last second,
   * frames from the PC stand-in are ignored, so two frame counters never mix. */
  if (port == LINK_PORT_MACHINE)
  {
    wire_seen = 1;
    wire_rx_tick = now;
  }
  else if (wire_seen && now - wire_rx_tick < LINK_LOSS_MS)
  {
    return;
  }
  /* A new machine, or the same one after a silence (it may have been
   * reflashed with firmware that has no panel_rx echo): forget the old echo. */
  if (port != machine_link.source || now - machine_link.last_rx_tick >= LINK_LOSS_MS)
  {
    machine_link.echo_seen = 0;
  }
  machine_link.last_rx_tick = now;
  machine_link.source = port;

  if (type == ML_TELEMETRY && len >= 10)
  {
    machine_link.machine_version = p[0];
    machine_link.machine_transport = p[1];
    machine_link.flags = get_u16(p + 2);
    machine_link.frame = get_i32(p + 4);
    machine_link.fps_x100 = get_u16(p + 8);
    machine_link.telemetry_count++;
    if (len >= 11)
    {
      /* the machine echoes how many PANEL_STATE frames it has heard */
      if (!machine_link.echo_seen || p[10] != machine_link.panel_rx)
      {
        machine_link.echo_tick = now;
      }
      machine_link.panel_rx = p[10];
      machine_link.echo_seen = 1;
    }
  }
  /* other types: ignored, so the machine can add messages later */
}

static void parse_byte(uint8_t port, uint8_t b)
{
  parser_t *ps = &parser[port - 1];
  uint32_t now = HAL_GetTick();
  if (ps->state != 0 && now - ps->last_tick > INTERBYTE_MS)
  {
    ps->state = 0;   /* the rest of that frame never came */
  }
  ps->last_tick = now;

  switch (ps->state)
  {
  case 0:
    if (b == ML_SOF) ps->state = 1;
    break;
  case 1:
    ps->type = b;
    ps->crc = crc8_update(0, b);
    ps->state = 2;
    break;
  case 2:
    if (b > ML_MAX_PAYLOAD)
    {
      machine_link.rx_errors++;
      ps->state = (b == ML_SOF) ? 1 : 0;
      break;
    }
    ps->len = b;
    ps->pos = 0;
    ps->crc = crc8_update(ps->crc, b);
    ps->state = b ? 3 : 4;
    break;
  case 3:
    ps->payload[ps->pos++] = b;
    ps->crc = crc8_update(ps->crc, b);
    if (ps->pos >= ps->len) ps->state = 4;
    break;
  default:
    if (b == ps->crc)
    {
      handle_frame(port, ps->type, ps->payload, ps->len);
      ps->state = 0;
    }
    else
    {
      machine_link.rx_errors++;
      /* the byte that failed as a CRC may be the start of the next frame */
      ps->state = (b == ML_SOF) ? 1 : 0;
    }
    break;
  }
}

static void rx_arm(uint8_t port)
{
  (void)HAL_UART_Receive_IT(port_uart(port), &rx_byte[port - 1], 1);
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *h)
{
  uint8_t port = uart_port(h);
  if (!port) return;
  /* HAL sets ErrorCode before it hands over a byte that came with an error. */
  uint32_t err = h->ErrorCode;
  if (err & (HAL_UART_ERROR_FE | HAL_UART_ERROR_NE | HAL_UART_ERROR_PE))
  {
    machine_link.rx_errors++;
    parser[port - 1].state = 0;          /* the byte is garbage: drop it and the frame */
  }
  else
  {
    if (err & HAL_UART_ERROR_ORE)
    {
      machine_link.rx_errors++;
      parser[port - 1].state = 0;        /* a byte was lost before this one */
    }
    parse_byte(port, rx_byte[port - 1]); /* this byte itself is good */
  }
  rx_arm(port);
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *h)
{
  uint8_t port = uart_port(h);
  if (!port) return;
  /* Counted in HAL_UART_RxCpltCallback. If HAL stopped receiving, start again. */
  if (h->RxState == HAL_UART_STATE_READY)
  {
    rx_arm(port);
  }
}

void USART1_IRQHandler(void) { HAL_UART_IRQHandler(&huart1); }
void USART3_IRQHandler(void) { HAL_UART_IRQHandler(&huart3); }

/* --------------------------------------------------------------- sending */

/* Frames due this round are gathered here, then sent on both ports at once. */
static uint8_t tx_batch[3 * (4 + ML_MAX_PAYLOAD)];
static uint16_t tx_batch_len;
static uint8_t tx_buf[sizeof tx_batch];

static void queue_frame(uint8_t type, const uint8_t *payload, uint8_t len)
{
  if (len > ML_MAX_PAYLOAD || tx_batch_len + 4u + len > sizeof tx_batch) return;
  uint8_t *f = &tx_batch[tx_batch_len];
  uint8_t crc = 0;
  f[0] = ML_SOF;
  f[1] = type;
  f[2] = len;
  crc = crc8_update(crc, type);
  crc = crc8_update(crc, len);
  for (uint8_t i = 0; i < len; i++)
  {
    f[3 + i] = payload[i];
    crc = crc8_update(crc, payload[i]);
  }
  f[3 + len] = crc;
  tx_batch_len = (uint16_t)(tx_batch_len + 4u + len);
  machine_link.tx_frames++;
}

static void flush_batch(void)
{
  if (tx_batch_len == 0) return;
  /* The last round is a few bytes (about 1 ms per 12); it is long gone by
   * now. If a port is still busy, give up on its old transfer. */
  for (uint32_t t0 = HAL_GetTick();
       (huart1.gState != HAL_UART_STATE_READY || huart3.gState != HAL_UART_STATE_READY) &&
       HAL_GetTick() - t0 < TX_WAIT_MS;)
  {
    osDelay(1);
  }
  for (uint8_t port = LINK_PORT_MACHINE; port <= LINK_PORT_PC; port++)
  {
    UART_HandleTypeDef *h = port_uart(port);
    if (h->gState != HAL_UART_STATE_READY)
    {
      (void)HAL_UART_AbortTransmit(h);
      machine_link.tx_drops++;
    }
  }
  for (uint16_t i = 0; i < tx_batch_len; i++) tx_buf[i] = tx_batch[i];
  if (HAL_UART_Transmit_IT(&huart3, tx_buf, tx_batch_len) != HAL_OK) machine_link.tx_drops++;
  if (HAL_UART_Transmit_IT(&huart1, tx_buf, tx_batch_len) != HAL_OK) machine_link.tx_drops++;
  tx_batch_len = 0;
}

static void queue_state(void)
{
  int16_t fr = machine_link.framing;
  uint16_t ex = machine_link.exposure;
  uint8_t p[8] = {
    ML_PROTOCOL_VERSION,
    machine_link.transport,
    (uint8_t)fr, (uint8_t)((uint16_t)fr >> 8),
    (uint8_t)ex, (uint8_t)(ex >> 8),
    machine_link.panel_flags,
    machine_link.fps_set
  };
  queue_frame(ML_PANEL_STATE, p, sizeof p);
}

/* Receiving should never stop, but if a call to HAL_UART_Receive_IT was ever
 * refused, nothing else would start it again. */
static void rx_keepalive(void)
{
  for (uint8_t port = LINK_PORT_MACHINE; port <= LINK_PORT_PC; port++)
  {
    __disable_irq();
    if (port_uart(port)->RxState == HAL_UART_STATE_READY)
    {
      rx_arm(port);
    }
    __enable_irq();
  }
}

/* Independent watchdog, about 2 s. Fed only while the UI keeps ticking, so a
 * hung UI or a hung link task resets the panel; the panel boots with the
 * transport at STOP and the motor board stops on the first PANEL_STATE (or on
 * its own after 1 s of silence). Frozen while a debugger halts the core. */
static void watchdog_start(void)
{
  __HAL_DBGMCU_FREEZE_IWDG();
  hiwdg.Instance = IWDG;
  hiwdg.Init.Prescaler = IWDG_PRESCALER_64;   /* 32 kHz LSI / 64 = 500 Hz */
  hiwdg.Init.Reload = 1000;                   /* 2 s */
  hiwdg.Init.Window = IWDG_WINDOW_DISABLE;
  hiwdg.Init.EWI = 0;
  if (HAL_IWDG_Init(&hiwdg) != HAL_OK) Error_Handler();
}

static void watchdog_feed(uint32_t now)
{
  static uint32_t last_ui_ticks, last_ui_change;
  uint32_t ui = machine_link.ui_ticks;
  if (ui != last_ui_ticks)
  {
    last_ui_ticks = ui;
    last_ui_change = now;
  }
  uint8_t booting = (ui == 0 && now < BOOT_GRACE_MS) ? 1u : 0u;
  if (booting || now - last_ui_change < UI_STALL_MS)
  {
    (void)HAL_IWDG_Refresh(&hiwdg);
  }
}

static void link_task(void *arg)
{
  uint32_t sent_version = 0xFFFFFFFFu;
  uint32_t last_state = 0;
  uint8_t step_seq = 0;
  uint8_t reset_seq = 0;
  uint8_t reset_repeats = 0;
  (void)arg;

  watchdog_start();

  for (;;)
  {
    uint32_t now = HAL_GetTick();
    watchdog_feed(now);
    rx_keepalive();

    uint32_t v = machine_link.panel_version;
    if (v != sent_version || now - last_state >= STATE_PERIOD_MS)
    {
      sent_version = v;
      last_state = now;
      queue_state();
    }

    __disable_irq();
    int8_t steps = machine_link.step_request;
    machine_link.step_request = 0;
    uint8_t reset = machine_link.reset_request;
    machine_link.reset_request = 0;
    __enable_irq();
    if (steps)
    {
      uint8_t p[2] = { ++step_seq, (uint8_t)steps };
      queue_frame(ML_STEP, p, sizeof p);
    }

    if (reset)
    {
      reset_seq++;
      reset_repeats = 3;
    }
    if (reset_repeats)
    {
      reset_repeats--;
      queue_frame(ML_COUNTER_RESET, &reset_seq, 1);
    }

    flush_batch();
    osDelay(10);
  }
}

/* ----------------------------------------------------------------- setup */

static void uart_setup(UART_HandleTypeDef *h, USART_TypeDef *inst, IRQn_Type irq)
{
  h->Instance = inst;
  h->Init.BaudRate = 115200;
  h->Init.WordLength = UART_WORDLENGTH_8B;
  h->Init.StopBits = UART_STOPBITS_1;
  h->Init.Parity = UART_PARITY_NONE;
  h->Init.Mode = UART_MODE_TX_RX;
  h->Init.HwFlowCtl = UART_HWCONTROL_NONE;
  h->Init.OverSampling = UART_OVERSAMPLING_16;
  h->Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
  h->Init.ClockPrescaler = UART_PRESCALER_DIV1;
  h->AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;
  if (HAL_UART_Init(h) != HAL_OK) Error_Handler();
  HAL_NVIC_SetPriority(irq, 6, 0);
  HAL_NVIC_EnableIRQ(irq);
}

void machine_link_init(void)
{
  RCC_PeriphCLKInitTypeDef clk = {0};
  clk.PeriphClockSelection = RCC_PERIPHCLK_USART1 | RCC_PERIPHCLK_USART3;
  clk.Usart1ClockSelection = RCC_USART1CLKSOURCE_PCLK2;
  clk.Usart3ClockSelection = RCC_USART3CLKSOURCE_PCLK1;
  HAL_RCCEx_PeriphCLKConfig(&clk);

  __HAL_RCC_USART1_CLK_ENABLE();
  __HAL_RCC_USART3_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOC_CLK_ENABLE();

  GPIO_InitTypeDef g = {0};
  g.Mode = GPIO_MODE_AF_PP;
  g.Pull = GPIO_PULLUP;
  g.Speed = GPIO_SPEED_FREQ_LOW;

  g.Pin = GPIO_PIN_9 | GPIO_PIN_10;
  g.Alternate = GPIO_AF7_USART1;
  HAL_GPIO_Init(GPIOA, &g);

  g.Pin = GPIO_PIN_10 | GPIO_PIN_11;
  g.Alternate = GPIO_AF7_USART3;
  HAL_GPIO_Init(GPIOC, &g);

  machine_link.exposure = 500;
  uart_setup(&huart1, USART1, USART1_IRQn);
  uart_setup(&huart3, USART3, USART3_IRQn);
  rx_arm(LINK_PORT_PC);
  rx_arm(LINK_PORT_MACHINE);
  machine_link.fps_set = LINK_FPS_DEFAULT;
  machine_link.magic = 0x4D4C4E4BUL;
}

void machine_link_start(void)
{
  static const osThreadAttr_t attr = {
    .name = "linkTask",
    .priority = (osPriority_t) osPriorityBelowNormal,
    .stack_size = 256 * 4
  };
  osThreadNew(link_task, NULL, &attr);
}

void board_led_set(uint8_t index, uint8_t on)
{
  static GPIO_TypeDef *const port[3] = { LED_GREEN_GPIO_Port, LED_BLUE_GPIO_Port, LED_RED_GPIO_Port };
  static const uint16_t pin[3] = { LED_GREEN_Pin, LED_BLUE_Pin, LED_RED_Pin };
  if (index > 2) return;
  HAL_GPIO_WritePin(port[index], pin[index], on ? GPIO_PIN_SET : GPIO_PIN_RESET);
  if (on) machine_link.leds |= (uint8_t)(1u << index);
  else    machine_link.leds &= (uint8_t)~(1u << index);
}
