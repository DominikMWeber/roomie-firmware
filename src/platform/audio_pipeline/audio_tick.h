/** @file audio_tick.h
 *
 * @brief Logical audio tick helper (Arduino-free).
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#ifndef __AUDIO_TICK_H__
#define __AUDIO_TICK_H__

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

/* ###### Return codes ###### */
#define AUDIO_TICK_OK 0
#define AUDIO_TICK_ERROR -1

    /* ###### Public types ###### */
    typedef struct
    {
        uint64_t next_tick_us;
        uint32_t period_us;
        uint8_t initialized;

    } audio_tick_t;

    /* ###### Public API ###### */

    /**
     * @brief Initialize a tick generator.
     *
     * @param[out] tick Tick instance.
     * @param[in] period_us Tick period in microseconds.
     *
     * @return AUDIO_TICK_OK on success, AUDIO_TICK_ERROR on invalid args.
     */
    int audio_tick_init(audio_tick_t *tick, uint32_t period_us);

    /**
     * @brief Reset the tick schedule.
     *
     * After reset, the next due tick is scheduled at @p now_us + period.
     *
     * @param[in,out] tick Tick instance.
     * @param[in] now_us Current time in microseconds.
     *
     * @return AUDIO_TICK_OK on success, AUDIO_TICK_ERROR on invalid args.
     */
    int audio_tick_reset(audio_tick_t *tick, uint64_t now_us);

    /**
     * @brief Get current time in microseconds (monotonic).
     *
     * Uses ESP-IDF's esp_timer as time source; no Arduino dependency.
     *
     * @return Current time in microseconds.
     */
    uint64_t get_audio_tick_now_us(void);

    /**
     * @brief Get how many ticks are due at @p now_us and advance internal schedule.
     *
     * @param[in,out] tick Tick instance.
     * @param[in] now_us Current time in microseconds.
     * @param[in] max_due Maximum number of ticks to report in one call.
     *
     * @return Number of due ticks in range [0..max_due].
     */
    uint16_t get_audio_tick_due(audio_tick_t *tick,
                                uint64_t now_us,
                                uint16_t max_due);

#ifdef __cplusplus
}
#endif

#endif /* __AUDIO_TICK_H__ */
