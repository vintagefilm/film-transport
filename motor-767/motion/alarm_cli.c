#include "alarm_cli.h"

#include <string.h>

static const char *skip_space(const char *text)
{
  while (*text == ' ' || *text == '\t') {
    text++;
  }
  return text;
}

alarm_cli_t alarm_cli_parse(const char *text)
{
  alarm_cli_t out;
  const char *word;

  out.kind = ALARM_CLI_BAD;
  out.reel = 0u;
  if (text == 0) {
    return out;
  }
  text = skip_space(text);
  if (*text == '\0') {
    out.kind = ALARM_CLI_PRINT;
    return out;
  }
  if ((text[0] != '1' && text[0] != '2') ||
      (text[1] != '\0' && text[1] != ' ' && text[1] != '\t')) {
    return out;
  }
  out.reel = (uint8_t)(text[0] - '0');
  word = skip_space(text + 1);
  if (strcmp(word, "on") == 0) {
    out.kind = ALARM_CLI_ON;
  } else if (strcmp(word, "off") == 0) {
    out.kind = ALARM_CLI_OFF;
  } else if (strcmp(word, "normal") == 0) {
    out.kind = ALARM_CLI_NORMAL;
  } else if (strcmp(word, "invert") == 0) {
    out.kind = ALARM_CLI_INVERT;
  } else {
    out.kind = ALARM_CLI_BAD;
    out.reel = 0u;
  }
  return out;
}
