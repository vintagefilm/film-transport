#include "can_cli_parse.h"

int can_cli_parse_u32(const char *text, uint32_t max, uint32_t *out)
{
  uint32_t value = 0u;
  uint8_t hex = 0u;
  uint8_t digits = 0u;

  if (text == 0 || *text == '\0' || out == 0) {
    return 0;
  }
  if (text[0] == '0' && (text[1] == 'x' || text[1] == 'X')) {
    hex = 1u;
    text += 2;
  } else {
    const char *p = text;
    while (*p != '\0') {
      if ((*p >= 'a' && *p <= 'f') || (*p >= 'A' && *p <= 'F')) {
        hex = 1u;
        break;
      }
      p++;
    }
  }

  while (*text != '\0') {
    uint8_t digit;
    if (*text >= '0' && *text <= '9') {
      digit = (uint8_t)(*text - '0');
    } else if (hex && *text >= 'a' && *text <= 'f') {
      digit = (uint8_t)(*text - 'a' + 10);
    } else if (hex && *text >= 'A' && *text <= 'F') {
      digit = (uint8_t)(*text - 'A' + 10);
    } else {
      return 0;
    }
    if (hex) {
      if (value > (0xFFFFFFFFu / 16u)) {
        return 0;
      }
      value = (value * 16u) + digit;
    } else {
      if (digit > 9u || value > (0xFFFFFFFFu / 10u)) {
        return 0;
      }
      value = (value * 10u) + digit;
    }
    digits++;
    text++;
  }
  if (digits == 0u || value > max) {
    return 0;
  }
  *out = value;
  return 1;
}

int can_cli_parse_hex_byte(const char *text, uint8_t *out)
{
  uint32_t value = 0u;
  uint8_t digits = 0u;

  if (text == 0 || *text == '\0' || out == 0) {
    return 0;
  }
  if (text[0] == '0' && (text[1] == 'x' || text[1] == 'X')) {
    text += 2;
  }

  while (*text != '\0') {
    uint8_t digit;
    if (*text >= '0' && *text <= '9') {
      digit = (uint8_t)(*text - '0');
    } else if (*text >= 'a' && *text <= 'f') {
      digit = (uint8_t)(*text - 'a' + 10);
    } else if (*text >= 'A' && *text <= 'F') {
      digit = (uint8_t)(*text - 'A' + 10);
    } else {
      return 0;
    }
    if (value > (0xFFu / 16u)) {
      return 0;
    }
    value = (value * 16u) + digit;
    digits++;
    text++;
  }
  if (digits == 0u || value > 0xFFu) {
    return 0;
  }
  *out = (uint8_t)value;
  return 1;
}
