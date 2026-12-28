/* 1 ms transport service shared by the main loop and the USART3 console.
 * Console and CAN waits call this so STOP, tension, ALM and link loss
 * still run while a command is printing or a pulse is timing out. */
#ifndef APP_LOOP_H
#define APP_LOOP_H

#include "panel_motor.h"

void app_loop_bind(panel_motor_t *motor);
void app_loop_service(void);

#endif /* APP_LOOP_H */
