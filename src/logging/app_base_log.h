/** @file app_base_log.h
 *
 * @brief Application adapter for base_log (ESP-IDF).
 *
 * NOTE: Logging is for humans, error codes are for machines.
 *
 * @par
 * Implements a base_log callback that routes low-level module logs
 * (drivers/libraries) to the ESP-IDF logging backend.
 *
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#ifndef __APP_BASE_LOG_H__
#define __APP_BASE_LOG_H__

#ifdef __cplusplus
extern "C"
{
#endif

/* ###### Includes ###### */
#include "base_log.h"

    /* ###### Public types ###### */

    /* ###### Public defines ###### */

    /* ###### Public variables and structs ###### */

    /* ###### Public functions ###### */

    /**
     * @brief Initialize the base logging adapter.
     *
     * Call once during application startup if desired.
     */
    void app_base_log_init(void);

    /**
     * @brief base_log callback implementation for the application.
     *
     * @param ctx   User-provided context pointer (unused by default).
     * @param level Log severity level.
     * @param tag   Module identifier string.
     * @param fmt   printf-style format string.
     */
    void app_base_log(void *ctx,
                      base_log_level_t level,
                      const char *tag,
                      const char *fmt,
                      ...);

#ifdef __cplusplus
}
#endif

#endif /* __APP_BASE_LOG_H__ */
