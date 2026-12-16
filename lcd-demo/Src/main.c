/* Riverdi 3.5" (RVA35HI-NUCLEO144A, ILI9488) demo for NUCLEO-U575ZI-Q:
 * title text, eight colour bars and an uptime counter that ticks every second. */
#include <stdio.h>
#include "main.h"
#include "lcd.h"

void SystemClock_Config(void);
static void SystemPower_Config(void);

#define NAVY RGB565(0, 0, 96)

static const uint16_t bars[8] = {
  COLOR_WHITE, COLOR_YELLOW, COLOR_CYAN, COLOR_GREEN,
  COLOR_MAGENTA, COLOR_RED, COLOR_BLUE, COLOR_BLACK,
};

int main(void)
{
  HAL_Init();
  SystemClock_Config();
  SystemPower_Config();

  if (HAL_ICACHE_ConfigAssociativityMode(ICACHE_1WAY) != HAL_OK) Error_Handler();
  if (HAL_ICACHE_Enable() != HAL_OK) Error_Handler();

  lcd_init();

  lcd_fill_rect(0, 0, LCD_WIDTH, LCD_HEIGHT, NAVY);
  lcd_draw_string(78, 12, "Hello from Claude!", COLOR_WHITE, NAVY, 3);
  lcd_draw_string(54, 52, "NUCLEO-U575ZI-Q + Riverdi 3.5in", COLOR_YELLOW, NAVY, 2);
  for (int i = 0; i < 8; i++)
    lcd_fill_rect(i * 60, 90, 60, 160, bars[i]);

  /* Read one pixel back from the middle of each bar. */
  for (int i = 0; i < 8; i++)
  {
    uint8_t rgb[3];
    lcd_read_pixel(i * 60 + 30, 170, rgb);
    lcd_diag.px[i][0] = rgb[0];
    lcd_diag.px[i][1] = rgb[1];
    lcd_diag.px[i][2] = rgb[2];
  }
  lcd_diag.stage = 4;

  char buf[32];
  uint32_t next = HAL_GetTick();
  while (1)
  {
    if ((int32_t)(HAL_GetTick() - next) >= 0)
    {
      snprintf(buf, sizeof buf, "Uptime: %lu s   ", (unsigned long)lcd_diag.seconds);
      lcd_draw_string(24, 272, buf, COLOR_WHITE, NAVY, 3);
      lcd_diag.seconds++;
      next += 1000;
    }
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
