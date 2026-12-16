/* HAL blink for NUCLEO-U575ZI-Q: lights LD1 green, LD2 blue, LD3 red in turn, 1 s each. */
#include "main.h"

void SystemClock_Config(void);
static void SystemPower_Config(void);

static const struct { GPIO_TypeDef *port; uint16_t pin; } leds[] = {
  { LD1_GPIO_PORT, LD1_PIN },
  { LD2_GPIO_PORT, LD2_PIN },
  { LD3_GPIO_PORT, LD3_PIN },
};
#define NUM_LEDS (sizeof leds / sizeof leds[0])

int main(void)
{
  HAL_Init();
  SystemClock_Config();
  SystemPower_Config();

  if (HAL_ICACHE_ConfigAssociativityMode(ICACHE_1WAY) != HAL_OK) Error_Handler();
  if (HAL_ICACHE_Enable() != HAL_OK) Error_Handler();

  /* Port G (LD3) is powered from VDDIO2, which is off after reset. */
  __HAL_RCC_PWR_CLK_ENABLE();
  HAL_PWREx_EnableVddIO2();

  __HAL_RCC_GPIOB_CLK_ENABLE();
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOG_CLK_ENABLE();

  GPIO_InitTypeDef gpio = {0};
  gpio.Mode  = GPIO_MODE_OUTPUT_PP;
  gpio.Pull  = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_LOW;
  for (unsigned i = 0; i < NUM_LEDS; i++)
  {
    HAL_GPIO_WritePin(leds[i].port, leds[i].pin, GPIO_PIN_RESET);
    gpio.Pin = leds[i].pin;
    HAL_GPIO_Init(leds[i].port, &gpio);
  }

  unsigned cur = 0;
  while (1)
  {
    HAL_GPIO_WritePin(leds[cur].port, leds[cur].pin, GPIO_PIN_SET);
    HAL_Delay(1000);
    HAL_GPIO_WritePin(leds[cur].port, leds[cur].pin, GPIO_PIN_RESET);
    cur = (cur + 1) % NUM_LEDS;
  }
}

/* 160 MHz from MSI (4 MHz) through the PLL, as in ST's GPIO_IOToggle example. */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef osc = {0};
  RCC_ClkInitTypeDef clk = {0};

  if (HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1) != HAL_OK) Error_Handler();

  osc.OscillatorType      = RCC_OSCILLATORTYPE_MSI;
  osc.MSIState            = RCC_MSI_ON;
  osc.MSICalibrationValue = RCC_MSICALIBRATION_DEFAULT;
  osc.MSIClockRange       = RCC_MSIRANGE_4;
  osc.PLL.PLLState        = RCC_PLL_ON;
  osc.PLL.PLLSource       = RCC_PLLSOURCE_MSI;
  osc.PLL.PLLMBOOST       = RCC_PLLMBOOST_DIV1;
  osc.PLL.PLLM            = 1;
  osc.PLL.PLLN            = 80;
  osc.PLL.PLLP            = 2;
  osc.PLL.PLLQ            = 2;
  osc.PLL.PLLR            = 2;
  osc.PLL.PLLRGE          = RCC_PLLVCIRANGE_0;
  osc.PLL.PLLFRACN        = 0;
  if (HAL_RCC_OscConfig(&osc) != HAL_OK) Error_Handler();

  clk.ClockType      = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_PCLK1
                     | RCC_CLOCKTYPE_PCLK2 | RCC_CLOCKTYPE_PCLK3;
  clk.SYSCLKSource   = RCC_SYSCLKSOURCE_PLLCLK;
  clk.AHBCLKDivider  = RCC_SYSCLK_DIV1;
  clk.APB1CLKDivider = RCC_HCLK_DIV1;
  clk.APB2CLKDivider = RCC_HCLK_DIV1;
  clk.APB3CLKDivider = RCC_HCLK_DIV1;
  if (HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_4) != HAL_OK) Error_Handler();
}

static void SystemPower_Config(void)
{
  HAL_PWREx_DisableUCPDDeadBattery();
  if (HAL_PWREx_ConfigSupply(PWR_SMPS_SUPPLY) != HAL_OK) Error_Handler();
}

void Error_Handler(void)
{
  __disable_irq();
  while (1) {}
}

#ifdef USE_FULL_ASSERT
void assert_failed(uint8_t *file, uint32_t line) { (void)file; (void)line; while (1) {} }
#endif
