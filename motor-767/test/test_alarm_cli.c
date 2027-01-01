#include "alarm_cli.h"

#include <stdio.h>

static int failures;

#define CHECK(cond)                                                          \
  do {                                                                       \
    if (!(cond)) {                                                           \
      fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);        \
      failures++;                                                            \
    }                                                                        \
  } while (0)

int main(void)
{
  alarm_cli_t cmd;

  cmd = alarm_cli_parse("");
  CHECK(cmd.kind == ALARM_CLI_PRINT);

  cmd = alarm_cli_parse("1 invert");
  CHECK(cmd.kind == ALARM_CLI_INVERT);
  CHECK(cmd.reel == 1u);

  cmd = alarm_cli_parse("2 off");
  CHECK(cmd.kind == ALARM_CLI_OFF);
  CHECK(cmd.reel == 2u);

  cmd = alarm_cli_parse("1 on");
  CHECK(cmd.kind == ALARM_CLI_ON);
  CHECK(cmd.reel == 1u);

  cmd = alarm_cli_parse("2 normal");
  CHECK(cmd.kind == ALARM_CLI_NORMAL);
  CHECK(cmd.reel == 2u);

  cmd = alarm_cli_parse("3 on");
  CHECK(cmd.kind == ALARM_CLI_BAD);

  cmd = alarm_cli_parse("1");
  CHECK(cmd.kind == ALARM_CLI_BAD);

  cmd = alarm_cli_parse("1 sideways");
  CHECK(cmd.kind == ALARM_CLI_BAD);

  if (failures != 0) {
    fprintf(stderr, "%d check(s) failed\n", failures);
    return 1;
  }
  printf("test_alarm_cli ok\n");
  return 0;
}
