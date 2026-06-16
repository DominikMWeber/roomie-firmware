/** @file error_handling.c
 *
 * @brief Application error handling for the Intercom firmware.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#include "error_handling.h"
#include <stddef.h>

static app_last_error_t s_last_error = {APP_ERROR_NONE, NULL};

void app_set_last_error(app_error_t code, const char* detail)
{
    s_last_error.code   = code;
    s_last_error.detail = detail;
}

app_last_error_t app_get_last_error(void) { return s_last_error; }
