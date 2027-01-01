/* COM3 `alm` command parse. No HAL. Host-tested. */
#ifndef ALARM_CLI_H
#define ALARM_CLI_H

#include <stdint.h>

#define ALARM_CLI_PRINT   0u
#define ALARM_CLI_ON      1u
#define ALARM_CLI_OFF     2u
#define ALARM_CLI_NORMAL  3u
#define ALARM_CLI_INVERT  4u
#define ALARM_CLI_BAD     5u

typedef struct {
  uint8_t kind;
  uint8_t reel; /* 1 or 2 when kind is not PRINT or BAD */
} alarm_cli_t;

/* text is the argument after `alm`, or "" for a bare `alm`. */
alarm_cli_t alarm_cli_parse(const char *text);

#endif /* ALARM_CLI_H */
