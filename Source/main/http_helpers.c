/**
 * @file http_helpers.c
 * @version 0.1
 * @author Cbaurtx
 * @date 04.05.2025
 * @copyright cbaurtx
 * @brief Module with http helper functions
 * @license MIT license
 * @details
 * Module with http helper fucntions url_decode
 */

#include <stdint.h>
#include "http_helpers.h"

/* Convert a hex character to its integer value (e.g., 'A' -> 10) */
static int hex2int(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

/**
 * @briet In-place URL decode
 * @details In-place URL decode: replaces %xx and + with decoded characters.
 * The string must be NULL terminated!
 */
void url_decode(char *str) {
    char *src = str;
    char *dst = str;

    while (*src) {
        if (*src == '%') {
            int hi = hex2int(*(src + 1));
            int lo = hex2int(*(src + 2));
            if (hi >= 0 && lo >= 0) {
                *dst++ = (char)((hi << 4) | lo);
                src += 3;
            } else {
                *dst++ = *src++;  // invalid %, copy as-is
            }
        } else if (*src == '+') {
            *dst++ = ' ';
            src++;
        } else {
            *dst++ = *src++;
        }
    }
    *dst = '\0';  // null-terminate
}

/**
 * @briet In-place decode hex string to uint32_t
 * @details In-place decode hex string to uint32_t
 * @return uint32_t value of hex string
 * The string must be NULL terminated!
 */
uint32_t hex_str_to_uint32(const char *hex, int length) {
  uint32_t result = 0;
  int digit;
  int digit_count = 0;

  while (*hex) {
    digit = hex2int(*hex);
    if (digit >= 0) {
      result = (result << 4) | digit; // Shift left by 4 bits and add digit
      hex++;
      digit_count++;
      if (digit_count > length)
        break;
    };
  }
  return result;
}
