/* UART4 panel link. Bytes land in a ring from the RX interrupt; main
 * drains them into the protocol parser. A line error restarts RX so a
 * hot-plug noise burst cannot leave the receiver off. */
#ifndef PANEL_LINK_H
#define PANEL_LINK_H

#include "panel_motor.h"

#include <stdint.h>

void panel_link_start(void);
void panel_link_drain(panel_motor_t *motor);
void panel_link_send(const uint8_t *data, uint16_t len);
void panel_link_poll(void);
uint32_t panel_link_drops(void);
uint32_t panel_link_errors(void);

#endif /* PANEL_LINK_H */
