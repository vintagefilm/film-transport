/*
 * Minimal bare-metal blink for NUCLEO-U575ZI-Q (STM32U575ZIT6Q, Cortex-M33).
 * No HAL, no CMSIS: just the few registers we need.
 *
 * LEDs on this board (UM2861): LD1 green = PC7, LD2 blue = PB7, LD3 red = PG2.
 * To retarget, change LED_PORT_* / LED_PIN below (and RCC/GPIO addresses for
 * other STM32 families).
 *
 * Clock: reset default MSIS = 4 MHz, no PLL setup needed.
 */
#include <stdint.h>

#define REG(addr) (*(volatile uint32_t *)(addr))

/* Non-secure peripheral aliases (TrustZone is off by default on the Nucleo) */
#define RCC_BASE        0x46020C00UL
#define RCC_AHB2ENR1    REG(RCC_BASE + 0x08C)

#define GPIOA_BASE      0x42020000UL
#define GPIO_STRIDE     0x400UL

/* ---- LED selection ---- */
#define LED_PORT_INDEX  2u      /* 0=A, 1=B, 2=C ... : PC7 = LD1 green */
#define LED_PIN         7u
#define BLINK_MS        500u
#define CPU_HZ          4000000u

#define LED_GPIO        (GPIOA_BASE + LED_PORT_INDEX * GPIO_STRIDE)
#define GPIO_MODER      REG(LED_GPIO + 0x00)
#define GPIO_BSRR       REG(LED_GPIO + 0x18)
#define GPIO_ODR        REG(LED_GPIO + 0x14)

/* SysTick (core) */
#define SYST_CSR        REG(0xE000E010UL)
#define SYST_RVR        REG(0xE000E014UL)
#define SYST_CVR        REG(0xE000E018UL)

static void delay_ms(uint32_t ms)
{
    SYST_RVR = (CPU_HZ / 1000u) - 1u;   /* 1 ms tick */
    SYST_CVR = 0;
    SYST_CSR = 5u;                      /* enable, processor clock, no IRQ */
    while (ms--) {
        while ((SYST_CSR & (1u << 16)) == 0) { }  /* COUNTFLAG */
    }
    SYST_CSR = 0;
}

int main(void)
{
    RCC_AHB2ENR1 |= (1u << LED_PORT_INDEX);     /* GPIOxEN */
    (void)RCC_AHB2ENR1;                         /* short delay after enable */

    GPIO_MODER = (GPIO_MODER & ~(3u << (LED_PIN * 2u))) | (1u << (LED_PIN * 2u)); /* output */

    for (;;) {
        if (GPIO_ODR & (1u << LED_PIN))
            GPIO_BSRR = 1u << (LED_PIN + 16u);  /* off */
        else
            GPIO_BSRR = 1u << LED_PIN;          /* on */
        delay_ms(BLINK_MS);
    }
}
