/* HAL blink for NUCLEO-U575ZI-Q: toggles LD1 (green, PC7) every 500 ms. */
#include "main.h"

void SystemClock_Config(void);
static void SystemPower_Config(void);

int main(void)
{
  HAL_Init();
  SystemClock_Config();
  SystemPower_Config();

  if (HAL_ICACHE_ConfigAssociativityMode(ICACHE_1WAY) != HAL_OK) Error_Handler();
  if (HAL_ICACHE_Enable() != HAL_OK) Error_Handler();

  __HAL_RCC_GPIOC_CLK_ENABLE();

  GPIO_InitTypeDef gpio = {0};
  gpio.Pin   = LD1_PIN;
  gpio.Mode  = GPIO_MODE_OUTPUT_PP;
  gpio.Pull  = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(LD1_GPIO_PORT, &gpio);

  while (1)
  {
    HAL_GPIO_TogglePin(LD1_GPIO_PORT, LD1_PIN);
    HAL_Delay(500);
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
