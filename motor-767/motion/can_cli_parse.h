/* USART3 CAN CLI number parsing. No HAL types.
 * IDs use base 0: 0x prefix or A-F means hex, otherwise decimal.
 * can raw data bytes are always hex, with or without a 0x prefix. */
#ifndef CAN_CLI_PARSE_H
#define CAN_CLI_PARSE_H

#include <stdint.h>

int can_cli_parse_u32(const char *text, uint32_t max, uint32_t *out);
int can_cli_parse_hex_byte(const char *text, uint8_t *out);

#endif /* CAN_CLI_PARSE_H */
