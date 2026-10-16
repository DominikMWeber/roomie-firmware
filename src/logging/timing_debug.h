/** @file timing_debug.h
 *
 * @brief Bring-up timing helpers, gated by ROOMIE_AUDIO_TIMING_DEBUG. No-ops
 * when disabled. Remove once AEC CPU-budget bring-up is done.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#ifndef __TIMING_DEBUG_H__
#define __TIMING_DEBUG_H__

/* ###### Includes ###### */
#include <stdbool.h>
#include <stdint.h>

#if ROOMIE_AUDIO_TIMING_DEBUG
#include <esp_timer.h>
#endif

/* ###### Public types ###### */

/**
 * @brief Running min/avg/max accumulator for one measured quantity.
 */
typedef struct
{
    uint32_t count;
    int64_t  sum_us;
    int64_t  min_us;
    int64_t  max_us;

} timing_stat_t;

#define TIMING_STAT_INIT                                                       \
    {.count = 0, .sum_us = 0, .min_us = INT64_MAX, .max_us = 0}

/* ###### Public functions ###### */

#if ROOMIE_AUDIO_TIMING_DEBUG

static inline int64_t timing_now_us(void) { return esp_timer_get_time(); }

static inline void timing_stat_sample(timing_stat_t* s, int64_t sample_us)
{
    s->count++;
    s->sum_us += sample_us;
    if (sample_us < s->min_us)
    {
        s->min_us = sample_us;
    }
    if (sample_us > s->max_us)
    {
        s->max_us = sample_us;
    }
}

static inline bool timing_stat_due(const timing_stat_t* s, uint32_t interval)
{
    return s->count >= interval;
}

static inline void timing_stat_reset(timing_stat_t* s)
{
    s->count  = 0;
    s->sum_us = 0;
    s->min_us = INT64_MAX;
    s->max_us = 0;
}

/* Logs min/avg/max via APP_LOGI (not APP_LOGD: debug level is compiled out
 * by LOG_LOCAL_LEVEL/CONFIG_LOG_MAXIMUM_LEVEL=INFO, and this macro is only
 * compiled in when ROOMIE_AUDIO_TIMING_DEBUG is set anyway; caller must have
 * app_log.h in scope) and resets the accumulator. */
#define TIMING_LOG_AND_RESET(stat_ptr, label)                                  \
    do                                                                         \
    {                                                                          \
        APP_LOGI(label " timing over %lu calls: "                              \
                       "min=%lldus avg=%lldus max=%lldus",                     \
                 (unsigned long)(stat_ptr)->count,                             \
                 (long long)(stat_ptr)->min_us,                                \
                 (long long)((stat_ptr)->sum_us / (stat_ptr)->count),          \
                 (long long)(stat_ptr)->max_us);                               \
        timing_stat_reset(stat_ptr);                                           \
    } while (0)

#else /* !ROOMIE_AUDIO_TIMING_DEBUG */

static inline int64_t timing_now_us(void) { return 0; }

static inline void timing_stat_sample(timing_stat_t* s, int64_t sample_us)
{
    (void)s;
    (void)sample_us;
}

static inline bool timing_stat_due(const timing_stat_t* s, uint32_t interval)
{
    (void)s;
    (void)interval;
    return false;
}

static inline void timing_stat_reset(timing_stat_t* s) { (void)s; }

#define TIMING_LOG_AND_RESET(stat_ptr, label)                                  \
    do                                                                         \
    {                                                                          \
    } while (0)

#endif /* ROOMIE_AUDIO_TIMING_DEBUG */

#endif /* __TIMING_DEBUG_H__ */

/*** end of file ***/
