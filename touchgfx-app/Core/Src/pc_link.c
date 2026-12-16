/* USART1 receiver for the PC monitor lines ("S,cpu,ram,hh,mm,ss\n") and the
 * board LED switches. USART1 (PA9 TX, PA10 RX) is wired to the ST-LINK
 * virtual COM port on NUCLEO-U575ZI-Q by default (UM2861, SB32/SB34 on). */
#include "main.h"
#include "pc_link.h"

volatile pc_link_t pc_link;

static UART_HandleTypeDef huart1;
static uint8_t rx_byte;
static char line[48];
static uint32_t line_len;

static int parse_uint(const char **p)
{
  int v = 0, digits = 0;
  while (**p >= '0' && **p <= '9') { v = v * 10 + (**p - '0'); (*p)++; digits++; }
  if (**p == ',') (*p)++;
  return digits ? v : -1;
}

static void handle_line(const char *s)
{
  if (s[0] != 'S' || s[1] != ',') return;
  const char *p = s + 2;
  int cpu = parse_uint(&p), ram = parse_uint(&p);
  int hh = parse_uint(&p), mm = parse_uint(&p), ss = parse_uint(&p);
  if (cpu < 0 || ram < 0 || hh < 0 || mm < 0 || ss < 0) return;
  pc_link.cpu = cpu > 100 ? 100 : (uint8_t)cpu;
  pc_link.ram = ram > 100 ? 100 : (uint8_t)ram;
  pc_link.hh = (uint8_t)hh;
  pc_link.mm = (uint8_t)mm;
  pc_link.ss = (uint8_t)ss;
  pc_link.last_tick = HAL_GetTick();
  pc_link.lines++;
}

void HAL_UART_MspInit(UART_HandleTypeDef *huart)
{
  if (huart->Instance != USART1) return;

  RCC_PeriphCLKInitTypeDef clk = {0};
  clk.PeriphClockSelection = RCC_PERIPHCLK_USART1;
  clk.Usart1ClockSelection = RCC_USART1CLKSOURCE_PCLK2;
  HAL_RCCEx_PeriphCLKConfig(&clk);

  __HAL_RCC_USART1_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();

  GPIO_InitTypeDef g = {0};
  g.Pin = GPIO_PIN_9 | GPIO_PIN_10;
  g.Mode = GPIO_MODE_AF_PP;
  g.Pull = GPIO_PULLUP;
  g.Speed = GPIO_SPEED_FREQ_LOW;
  g.Alternate = GPIO_AF7_USART1;
  HAL_GPIO_Init(GPIOA, &g);

  HAL_NVIC_SetPriority(USART1_IRQn, 6, 0);
  HAL_NVIC_EnableIRQ(USART1_IRQn);
}

void pc_link_init(void)
{
  huart1.Instance = USART1;
  huart1.Init.BaudRate = 115200;
  huart1.Init.WordLength = UART_WORDLENGTH_8B;
  huart1.Init.StopBits = UART_STOPBITS_1;
  huart1.Init.Parity = UART_PARITY_NONE;
  huart1.Init.Mode = UART_MODE_TX_RX;
  huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart1.Init.OverSampling = UART_OVERSAMPLING_16;
  huart1.Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
  huart1.Init.ClockPrescaler = UART_PRESCALER_DIV1;
  huart1.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;
  if (HAL_UART_Init(&huart1) != HAL_OK) Error_Handler();

  pc_link.magic = 0x50434C4BUL;
  HAL_UART_Receive_IT(&huart1, &rx_byte, 1);
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
  if (huart->Instance != USART1) return;
  char c = (char)rx_byte;
  if (c == '\n' || c == '\r')
  {
    if (line_len) { line[line_len] = 0; handle_line(line); }
    line_len = 0;
  }
  else if (line_len < sizeof line - 1)
  {
    line[line_len++] = c;
  }
  else
  {
    line_len = 0;   /* overlong line: drop it */
  }
  HAL_UART_Receive_IT(&huart1, &rx_byte, 1);
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
  if (huart->Instance != USART1) return;
  line_len = 0;
  HAL_UART_Receive_IT(&huart1, &rx_byte, 1);   /* resume after overrun/noise */
}

void USART1_IRQHandler(void)
{
  HAL_UART_IRQHandler(&huart1);
}

void board_led_set(uint8_t index, uint8_t on)
{
  static GPIO_TypeDef *const port[3] = { LED_GREEN_GPIO_Port, LED_BLUE_GPIO_Port, LED_RED_GPIO_Port };
  static const uint16_t pin[3] = { LED_GREEN_Pin, LED_BLUE_Pin, LED_RED_Pin };
  if (index > 2) return;
  HAL_GPIO_WritePin(port[index], pin[index], on ? GPIO_PIN_SET : GPIO_PIN_RESET);
  if (on) pc_link.leds |= (uint8_t)(1u << index);
  else    pc_link.leds &= (uint8_t)~(1u << index);
}
