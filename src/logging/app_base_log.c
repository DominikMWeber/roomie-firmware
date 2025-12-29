/** @file app_base_log.c
 *
 * @brief Application adapter for base_log (ESP-IDF).
 *
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#include "app_base_log.h"

/* ###### Includes ###### */
#include <stdarg.h>
#include <stdio.h>
#include "esp_log.h"

/* ###### Private defines ###### */

/* ###### Private variables ###### */

/* ###### Private functions ###### */

/* ###### Public functions ###### */

void app_base_log_init(void)
{
    esp_log_level_set("*", ESP_LOG_VERBOSE); // Enable all logs
}

void app_base_log(void *ctx,
                  base_log_level_t level,
                  const char *tag,
                  const char *fmt,
                  ...)
{
    (void)ctx;
    const char *t = tag ? tag : "BASE";

    char buffer[256];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buffer, sizeof(buffer), fmt, ap);
    va_end(ap);

    switch (level)
    {
    case BASE_LOG_ERROR:
    {
        ESP_LOGE(t, "%s", buffer);
        break;
    }
    case BASE_LOG_WARN:
    {
        ESP_LOGW(t, "%s", buffer);
        break;
    }
    case BASE_LOG_INFO:
    {
        ESP_LOGI(t, "%s", buffer);
        break;
    }
    case BASE_LOG_DEBUG:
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
