/* Serial link to the machine's STM32 (USART3) and to the PC simulator over the
 * ST-LINK virtual COM port (USART1). The frame format and the messages are
 * described in machine_link.h.
 *
 * Receiving runs in the UART interrupts (one byte at a time into a small frame
 * parser per port). Sending runs in its own task, which watches the values the
 * UI writes into machine_link and sends them out on both ports. */
#include "main.h"
#include "cmsis_os2.h"
#include "machine_link.h"

volatile machine_link_t machine_link;

static UART_HandleTypeDef huart1;   /* ST-LINK VCP, PA9 TX / PA10 RX  */
static UART_HandleTypeDef huart3;   /* machine wire, PC10 TX / PC11 RX */

#define ML_MAX_PAYLOAD LINK_MAX_PAYLOAD
#define STATE_PERIOD_MS 200
#define LINK_PORT_MACHINE 1
#define LINK_PORT_PC 2

#define crc8_update link_crc8

/* ------------------------------------------------------------- receiving */

typedef struct
{
  uint8_t state;     /* 0 wait SOF, 1 type, 2 len, 3 payload, 4 crc */
  uint8_t type;
  uint8_t len;
  uint8_t pos;
  uint8_t crc;
  uint8_t payload[ML_MAX_PAYLOAD];
} parser_t;

static parser_t parser[2];

static int16_t get_i16(const uint8_t *p) { return (int16_t)(p[0] | (p[1] << 8)); }
static uint16_t get_u16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static int32_t get_i32(const uint8_t *p)
{
  return (int32_t)((uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24));
}

static uint32_t wire_rx_tick;   /* last good frame from the motor board's wire */

static void handle_frame(uint8_t port, uint8_t type, const uint8_t *p, uint8_t len)
{
  uint32_t now = HAL_GetTick();
  machine_link.rx_frames++;
  /* The real motor board wins: while it has spoken in the last second,
   * frames from the PC stand-in are ignored, so two frame counters never mix. */
  if (port == 1)
  {
    wire_rx_tick = now;
  }
  else if (wire_rx_tick != 0 && now - wire_rx_tick < LINK_LOSS_MS)
  {
    return;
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
  (void)get_i16;
}

static void parse_byte(uint8_t port, uint8_t b)
{
  parser_t *ps = &parser[port - 1];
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
    }
    else
    {
      machine_link.rx_errors++;
    }
    ps->state = 0;
    break;
  }
}

static void uart_irq(USART_TypeDef *u, uint8_t port)
{
  uint32_t isr = u->ISR;
  if (isr & (USART_ISR_ORE | USART_ISR_NE | USART_ISR_FE | USART_ISR_PE))
  {
    u->ICR = USART_ICR_ORECF | USART_ICR_NECF | USART_ICR_FECF | USART_ICR_PECF;
    machine_link.rx_errors++;
    parser[port - 1].state = 0;
  }
  while (u->ISR & USART_ISR_RXNE_RXFNE)
  {
    parse_byte(port, (uint8_t)u->RDR);
  }
}

void USART1_IRQHandler(void) { uart_irq(USART1, LINK_PORT_PC); }
void USART3_IRQHandler(void) { uart_irq(USART3, LINK_PORT_MACHINE); }

/* --------------------------------------------------------------- sending */

static void uart_send(USART_TypeDef *u, const uint8_t *d, uint32_t n)
{
  for (uint32_t i = 0; i < n; i++)
  {
    uint32_t t0 = HAL_GetTick();
    while (!(u->ISR & USART_ISR_TXE_TXFNF))
    {
      if (HAL_GetTick() - t0 > 5) return;   /* never hang the task */
    }
    u->TDR = d[i];
  }
}

static void send_frame(uint8_t type, const uint8_t *payload, uint8_t len)
{
  uint8_t f[3 + ML_MAX_PAYLOAD + 1];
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
  uart_send(USART3, f, (uint32_t)len + 4u);
  uart_send(USART1, f, (uint32_t)len + 4u);
  machine_link.tx_frames++;
}

static void send_state(void)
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
  send_frame(ML_PANEL_STATE, p, sizeof p);
}

static void link_task(void *arg)
{
  uint32_t sent_version = 0xFFFFFFFFu;
  uint32_t last_state = 0;
  uint8_t step_seq = 0;
  uint8_t reset_seq = 0;
  uint8_t reset_repeats = 0;
  (void)arg;

  for (;;)
  {
    uint32_t now = HAL_GetTick();
    uint32_t v = machine_link.panel_version;
    if (v != sent_version || now - last_state >= STATE_PERIOD_MS)
    {
      sent_version = v;
      last_state = now;
      send_state();
    }

    __disable_irq();
    int8_t steps = machine_link.step_request;
    machine_link.step_request = 0;
    __enable_irq();
    if (steps)
    {
      uint8_t p[2] = { ++step_seq, (uint8_t)steps };
      send_frame(ML_STEP, p, sizeof p);
    }

    if (machine_link.reset_request)
    {
      machine_link.reset_request = 0;
      reset_seq++;
      reset_repeats = 3;
    }
    if (reset_repeats)
    {
      reset_repeats--;
      send_frame(ML_COUNTER_RESET, &reset_seq, 1);
    }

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

  inst->ICR = USART_ICR_ORECF | USART_ICR_NECF | USART_ICR_FECF | USART_ICR_PECF;
  inst->CR1 |= USART_CR1_RXNEIE_RXFNEIE;   /* we read RDR ourselves */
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
