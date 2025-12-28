/** @file base_log.h
 *
 * @brief Base logging interface for drivers and reusable libraries.
 *
 * @par
 * Provides a lightweight, policy-free logging facade that can be used
 * by low-level modules without depending on application logging or
 * error handling.
 *
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#ifndef __BASE_LOG_H__
#define __BASE_LOG_H__

#ifdef __cplusplus
extern "C"
{
#endif

    /* ###### Includes ###### */

    /* ###### Public types ###### */

    /**
     * @brief Base log severity levels.
     */
    typedef enum
    {
        BASE_LOG_ERROR = 0, /**< Error condition */
        BASE_LOG_WARN,      /**< Warning condition */
        BASE_LOG_INFO,      /**< Informational message */
        BASE_LOG_DEBUG      /**< Debug message */
    } base_log_level_t;

    /**
     * @brief Log callback function type.
     *
     * @param ctx   User-provided context pointer.
     * @param level Log severity level.
     * @param tag   Module identifier string.
     * @param fmt   printf-style format string.
     */
    typedef void (*base_log_fn_t)(
        void *ctx,
        base_log_level_t level,
        const char *tag,
        const char *fmt,
        ...);

    /**
     * @brief Logging configuration container.
     *
     * This struct is typically embedded into driver or library
     * configuration and instance structures.
     */
    typedef struct
    {
        base_log_fn_t fn;       /**< Log callback (NULL = disabled) */
        void *ctx;              /**< User context */
        const char *tag;        /**< Module identifier */
        base_log_level_t level; /**< Minimum log level */
    } base_log_t;

/* ###### Public macros ###### */

/**
 * @brief Emit a base log message.
 *
 * Logging is performed only if a callback is configured and the
 * message level is enabled.
 *
 * @param log Logging configuration.
 * @param lvl Log severity level.
 * @param fmt printf-style format string.
 */
#define BASE_LOG(log, lvl, fmt, ...)                 \
    do                                               \
    {                                                \
        if ((log).fn && ((lvl) <= (log).level))      \
        {                                            \
            (log).fn((log).ctx,                      \
                     (lvl),                          \
                     (log).tag ? (log).tag : "BASE", \
                     fmt, ##__VA_ARGS__);            \
        }                                            \
    } while (0)

    /* ###### Public variables ###### */

    /* ###### Public functions ###### */

#ifdef __cplusplus
}
#endif

#endif /* __BASE_LOG_H__ */
