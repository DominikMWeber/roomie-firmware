/** @file audio_decim_drv.h
 *
 * @brief Simple decimator module for audio blocks.
 *        Input:  256 samples @ 48 kHz (int16)
 *        Output: 256 samples @ 16 kHz (÷3) or 8 kHz (÷6)
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2026 Dominik Weber. All rights reserved.
 */

#ifndef __AUDIO_DECIM_DRV_H__
#define __AUDIO_DECIM_DRV_H__

#ifdef __cplusplus
extern "C"
{
#endif

/* ###### Includes ###### */
#include <stdbool.h>
#include <stdint.h>
#include "base_log.h"

/* ###### Global defines and switches ###### */
#define AUDIO_DECIM_DRV_OK 0
#define AUDIO_DECIM_DRV_ERROR -1

/* ###### Configuration constants ###### */
#define AUDIO_DECIM_DRV_BLOCK_LEN (256)

    /* ###### Global variables and structs ###### */

    typedef enum
    {
        AUDIO_DECIM_DRV_RATE_16KHZ = 0, /* 48k -> 16k (÷3) */
        AUDIO_DECIM_DRV_RATE_8KHZ       /* 48k -> 8k  (÷6) */

    } audio_decim_drv_rate_t;

    typedef enum
    {
        AUDIO_DECIM_DRV_FILTER_BOX_ONLY = 0, /* cheapest, OK for intercom */
        AUDIO_DECIM_DRV_FILTER_BOX_PLUS_FIR  /* better alias rejection */

    } audio_decim_drv_filter_t;

    typedef struct
    {
        audio_decim_drv_rate_t out_rate;
        audio_decim_drv_filter_t filter;

        base_log_t log; /* logging interface */

    } audio_decim_drv_config_t;

    typedef struct
    {
        audio_decim_drv_config_t cfg;

        int decim_factor; /* 3 or 6 */
        int in_fill;      /* number of samples currently stored in in_buf */
        bool initialized;

        int16_t in_buf[AUDIO_DECIM_DRV_BLOCK_LEN * 6]; /* max needed: 256*6 = 1536 */

        /* FIR state (only used when BOX_PLUS_FIR) */
        int fir_len;
        int fir_hist_len;
        int16_t fir_hist[64]; /* enough for small FIRs */
        int fir_hist_wr;

    } audio_decim_drv_t;

    /* ###### Header functions ###### */

    /**
     * @brief Opens the decimator module.
     *
     * @param[out] dev Driver instance
     * @param[in]  cfg Configuration
     *
     * @return AUDIO_DECIM_DRV_OK / AUDIO_DECIM_DRV_ERROR
     */
    int audio_decim_drv_open(audio_decim_drv_t *dev, const audio_decim_drv_config_t *cfg);

    /**
     * @brief Push one input block of 256 samples @ 48 kHz into the decimator.
     *
     * @param[in,out] dev     Driver instance
     * @param[in]     in_256  256 input samples @ 48 kHz
     *
     * @return AUDIO_DECIM_DRV_OK / AUDIO_DECIM_DRV_ERROR
     */
    int audio_decim_drv_push_256(audio_decim_drv_t *dev, const int16_t *in_256);

    /**
     * @brief Pop one output block of 256 samples at the configured output rate.
     *
     * Returns OK only when enough input has been buffered (3 blocks for 16 kHz, 6 blocks for 8 kHz).
     * Non-blocking: if not ready, returns ERROR (no logging).
     *
     * @param[in,out] dev      Driver instance
     * @param[out]    out_256  256 output samples (8 kHz or 16 kHz)
     *
     * @return AUDIO_DECIM_DRV_OK if ready, else AUDIO_DECIM_DRV_ERROR
     */
    int audio_decim_drv_pop_256(audio_decim_drv_t *dev, int16_t *out_256);

    /**
     * @brief Close the decimator module.
     *
     * @param[in,out] dev Driver instance
     *
     * @return AUDIO_DECIM_DRV_OK / AUDIO_DECIM_DRV_ERROR
     */
    int audio_decim_drv_close(audio_decim_drv_t *dev);

#ifdef __cplusplus
}
#endif

#endif /* __AUDIO_DECIM_DRV_H__ */
