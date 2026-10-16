/** @file audio_frame_fifo.c
 *
 * @brief Non-blocking FIFO for fixed-size audio frames (single-loop friendly).
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

/* ###### Includes ###### */
#include "platform/audio_pipeline/audio_frame_fifo.h"

#include <string.h>

/* ###### Private functions ###### */
static uint16_t audio_frame_fifo_advance(uint16_t index, uint16_t capacity);

/* ###### Public function implementation ###### */
int audio_frame_fifo_init(audio_frame_fifo_t* fifo, audio_frame_t* storage,
                          uint16_t                           capacity_frames,
                          audio_frame_fifo_overflow_policy_t overflow_policy)
{
    if (NULL == fifo || NULL == storage)
    {
        return AUDIO_FRAME_FIFO_ERROR;
    }

    if (0 == capacity_frames)
    {
        return AUDIO_FRAME_FIFO_ERROR;
    }

    fifo->frames          = storage;
    fifo->capacity        = capacity_frames;
    fifo->head            = 0;
    fifo->tail            = 0;
    fifo->count           = 0;
    fifo->overflow_policy = overflow_policy;
    fifo->dropped_frames  = 0;

    return AUDIO_FRAME_FIFO_OK;
}

int audio_frame_fifo_clear(audio_frame_fifo_t* fifo)
{
    if (NULL == fifo)
    {
        return AUDIO_FRAME_FIFO_ERROR;
    }

    fifo->head           = 0;
    fifo->tail           = 0;
    fifo->count          = 0;
    fifo->dropped_frames = 0;

    return AUDIO_FRAME_FIFO_OK;
}

uint16_t get_audio_frame_fifo_count(const audio_frame_fifo_t* fifo)
{
    if (NULL == fifo)
    {
        return 0;
    }

    return fifo->count;
}

uint16_t get_audio_frame_fifo_capacity(const audio_frame_fifo_t* fifo)
{
    if (NULL == fifo)
    {
        return 0;
    }

    return fifo->capacity;
}

uint32_t get_audio_frame_fifo_dropped(const audio_frame_fifo_t* fifo)
{
    if (NULL == fifo)
    {
        return 0;
    }

    return fifo->dropped_frames;
}

int audio_frame_fifo_push(audio_frame_fifo_t* fifo, const audio_frame_t* frame)
{
    if (NULL == fifo || NULL == fifo->frames || NULL == frame)
    {
        return AUDIO_FRAME_FIFO_ERROR;
    }

    if (fifo->count < fifo->capacity)
    {
        memcpy(&fifo->frames[fifo->head], frame, sizeof(*frame));
        fifo->head = audio_frame_fifo_advance(fifo->head, fifo->capacity);
        fifo->count++;
        return AUDIO_FRAME_FIFO_OK;
    }

    /* FIFO is full. */
    fifo->dropped_frames++;

    if (AUDIO_FRAME_FIFO_OVERFLOW_DROP_NEWEST == fifo->overflow_policy)
    {
        return AUDIO_FRAME_FIFO_ERROR;
    }

    if (AUDIO_FRAME_FIFO_OVERFLOW_OVERWRITE_OLDEST == fifo->overflow_policy)
    {
        /* Drop oldest by advancing tail, then store the new frame. */
        fifo->tail = audio_frame_fifo_advance(fifo->tail, fifo->capacity);

        memcpy(&fifo->frames[fifo->head], frame, sizeof(*frame));
        fifo->head = audio_frame_fifo_advance(fifo->head, fifo->capacity);

        /* count stays == capacity */
        return AUDIO_FRAME_FIFO_OK;
    }

    return AUDIO_FRAME_FIFO_ERROR;
}

int audio_frame_fifo_pop(audio_frame_fifo_t* fifo, audio_frame_t* out_frame)
{
    if (NULL == fifo || NULL == fifo->frames || NULL == out_frame)
    {
        return AUDIO_FRAME_FIFO_ERROR;
    }

    if (0 == fifo->count)
    {
        return AUDIO_FRAME_FIFO_ERROR;
    }

    memcpy(out_frame, &fifo->frames[fifo->tail], sizeof(*out_frame));
    fifo->tail = audio_frame_fifo_advance(fifo->tail, fifo->capacity);
    fifo->count--;

    return AUDIO_FRAME_FIFO_OK;
}

/* ###### Private functions implementation ###### */
static uint16_t audio_frame_fifo_advance(uint16_t index, uint16_t capacity)
{
    index++;
    if (index >= capacity)
    {
        index = 0;
    }

    return index;
}
