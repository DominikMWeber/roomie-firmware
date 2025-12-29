/** @file app_log.c
 *
 * @brief Application logging interface.
 *
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#include "app_log.h"

/* ###### Includes ###### */
#include <stdarg.h>
#include <stdio.h>
#include "esp_log.h"

/* ###### Private defines ###### */

/* ###### Private variables ###### */

/* ###### Private functions ###### */

/* ###### Public functions ###### */

void app_log_init(void)
{
    esp_log_level_set("*", ESP_LOG_VERBOSE); // Enable all logs
}

void app_log_write(app_log_level_t level,
                   const char *tag,
                   const char *fmt,
                   ...)
{
    const char *t = tag ? tag : APP_LOG_TAG;

    char buffer[256];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buffer, sizeof(buffer), fmt, ap);
    va_end(ap);

    switch (level)
    {
    case APP_LOG_ERROR:
    {
        ESP_LOGE(t, "%s", buffer);
        break;
    }
    case APP_LOG_WARN:
    {
        ESP_LOGW(t, "%s", buffer);
        break;
    }
    case APP_LOG_INFO:
    {
        ESP_LOGI(t, "%s", buffer);
        break;
    }
    case APP_LOG_DEBUG:
    {
        ESP_LOGD(t, "%s", buffer);
        break;
    }
    default:
    {
        break;
    }
    }
}
