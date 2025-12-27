/**
 * @file http_helpers.h
 * @version 0.1
 * @author Cbaurtx
 * @date 04.05.2025
 * @copyright cbaurtx
 * @brief Module with http helper functions
 * @license MIT license
 * @details
 * Module with http helper fucntions url_decode
 */

#ifndef HTTP_HELPERS_H
#define HTTP_HELPERS_H

#include <stdint.h>

/**
 * @briet In-place URL decode
 * @details In-place URL decode: replaces %xx and + with decoded characters.
 * The string must be NULL terminated!
 */
void url_decode(char *str);

/**
 * @briet In-place decode hex string to uint32_t
 * @details In-place decode hex string to uint32_t
 * @return uint32_t value of hex string
 * The string must be NULL terminated!
 */
uint32_t hex_str_to_uint32(const char *hex, int length);

#endif
