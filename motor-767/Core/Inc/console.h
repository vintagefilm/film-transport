/* USART3 bench console. Commands are lines ending in CR or LF.
 * Live encoder streaming stays on USART3 and does not touch UART4. */
#ifndef CONSOLE_H
#define CONSOLE_H

#include <stdint.h>

#include "panel_motor.h"

void console_init(void);
void console_bind_motor(panel_motor_t *motor);
void console_puts(const char *text);
void console_poll(void);
void console_rx_isr(void);
void console_rx_rearm(void);
void console_tx_cplt(void);
uint8_t console_streaming(void);

#endif /* CONSOLE_H */
