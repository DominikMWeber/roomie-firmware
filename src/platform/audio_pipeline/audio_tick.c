/** @file audio_tick.c
 *
 * @brief Logical audio tick helper (Arduino-free).
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

/* ###### Includes ###### */
#include "platform/audio_pipeline/audio_tick.h"

#include <esp_timer.h>

/* ###### Public function implementation ###### */
int audio_tick_init(audio_tick_t* tick, uint32_t period_us)
{
    if (NULL == tick)
    {
        return AUDIO_TICK_ERROR;
    }

    if (0 == period_us)
    {
        return AUDIO_TICK_ERROR;
    }

    tick->next_tick_us = 0;
    tick->period_us    = period_us;
    tick->initialized  = 0;

    return AUDIO_TICK_OK;
}

int audio_tick_reset(audio_tick_t* tick, uint64_t now_us)
{
    if (NULL == tick)
    {
        return AUDIO_TICK_ERROR;
    }

    if (0 == tick->period_us)
    {
        return AUDIO_TICK_ERROR;
    }

    tick->next_tick_us = now_us + (uint64_t)tick->period_us;
    tick->initialized  = 1;

    return AUDIO_TICK_OK;
}

uint64_t get_audio_tick_now_us(void)
{
    const int64_t now_us = esp_timer_get_time();

    if (now_us <= 0)
    {
        return 0;
    }

    return (uint64_t)now_us;
}

uint16_t get_audio_tick_due(audio_tick_t* tick, uint64_t now_us,
                            uint16_t max_due)
{
    if (NULL == tick)
    {
        return 0;
    }

    if (0 == tick->period_us)
    {
        return 0;
    }

    if (0 == max_due)
    {
        return 0;
    }

    /* Lazy init: schedule the first tick at now + period, but don't emit a tick
     * immediately. */
    if (0 == tick->initialized)
    {
        tick->next_tick_us = now_us + (uint64_t)tick->period_us;
        tick->initialized  = 1;
        return 0;
    }

    if (now_us < tick->next_tick_us)
    {
        return 0;
    }

    const uint64_t delta_us = now_us - tick->next_tick_us;
    uint64_t       due      = 1 + (delta_us / (uint64_t)tick->period_us);

    if (due > (uint64_t)max_due)
    {
        due = (uint64_t)max_due;
    }

    tick->next_tick_us += ((uint64_t)tick->period_us * due);

    return (uint16_t)due;
}
