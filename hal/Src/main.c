/*
 * HAL blink for NUCLEO-U575ZI-Q (STM32U575ZIT6Q).
 * Uses ST's STM32CubeU5 HAL. Blinks LD1 (green, PC7) at 1 Hz.
 * Clock: reset default MSIS 4 MHz; HAL_Init() sets up the 1 ms SysTick.
 */
#include "stm32u5xx_hal.h"

#define LED_GPIO_PORT   GPIOC
#define LED_PIN         GPIO_PIN_7
#define LED_CLK_ENABLE() __HAL_RCC_GPIOC_CLK_ENABLE()

int main(void)
{
    HAL_Init();

    LED_CLK_ENABLE();
    GPIO_InitTypeDef gpio = {0};
    gpio.Pin   = LED_PIN;
    gpio.Mode  = GPIO_MODE_OUTPUT_PP;
    gpio.Pull  = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(LED_GPIO_PORT, &gpio);

    for (;;) {
        HAL_GPIO_TogglePin(LED_GPIO_PORT, LED_PIN);
        HAL_Delay(500);
    }
}
