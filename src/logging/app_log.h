/** @file app_log.h
 *
 * @brief Application logging interface.
 *
 * NOTE: Logging is for humans, error codes are for machines.
 *
 * @par
 * Provides application-level logging macros and an initialization
 * function. Application logging is policy-aware and may be connected
 * to error handling and system state.
 *
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#ifndef __APP_LOG_H__
#define __APP_LOG_H__

#ifdef __cplusplus
extern "C"
{
#endif

/* ###### Includes ###### */
#include "esp_log.h"

    /* ###### Public types ###### */

    /**
     * @brief Application log severity levels.
     */
    typedef enum
    {
        APP_LOG_ERROR = 0, /**< Error condition */
        APP_LOG_WARN,      /**< Warning condition */
        APP_LOG_INFO,      /**< Informational message */
        APP_LOG_DEBUG      /**< Debug message */
    } app_log_level_t;

/* ###### Public defines ###### */

/**
 * @brief Default application log tag.
 */
#ifndef APP_LOG_TAG
#define APP_LOG_TAG "APP"
#endif

    /* ###### Public variables and structs ###### */

    /* ###### Public functions ###### */

    /**
     * @brief Initialize application logging.
     *
     * Call once during application startup.
     */
    void app_log_init(void);

    /**
     * @brief Write an application log message.
     *
     * @param level Application log level.
     * @param tag   Log tag (NULL uses APP_LOG_TAG).
     * @param fmt   printf-style format string.
     */
    void app_log_write(app_log_level_t level,
                       const char *tag,
                       const char *fmt,
                       ...);

    /* ###### Convenience macros ###### */

#define APP_LOGE(fmt, ...) app_log_write(APP_LOG_ERROR, APP_LOG_TAG, fmt, ##__VA_ARGS__)
#define APP_LOGW(fmt, ...) app_log_write(APP_LOG_WARN, APP_LOG_TAG, fmt, ##__VA_ARGS__)
#define APP_LOGI(fmt, ...) app_log_write(APP_LOG_INFO, APP_LOG_TAG, fmt, ##__VA_ARGS__)
#define APP_LOGD(fmt, ...) app_log_write(APP_LOG_DEBUG, APP_LOG_TAG, fmt, ##__VA_ARGS__)

#ifdef __cplusplus
}
#endif

#endif /* __APP_LOG_H__ */
