/* ###### Includes ###### */
#include "audio_decim_drv.h"

#include <string.h>

/* ###### Private defines ###### */
#define AUDIO_DECIM_DRV_MAX_IN_SAMPLES (AUDIO_DECIM_DRV_BLOCK_LEN * 6)
#define AUDIO_DECIM_DRV_FIR_MAX_LEN    63

/* ###### Private FIR coefficients ######
 * Small low-pass FIRs intended for speech-band anti-aliasing.
 * Coefficients are Q15.
 *
 * NOTE:
 * - These are deliberately small to keep CPU low.
 * - The BOX stage already helps; FIR stage improves alias suppression.
 */

/* For 48k -> 16k (M=3): modest LPF (~6-7kHz region, speech-friendly) */
static const int16_t s_fir_q15_m3[] = {
    -228,  -380,  -356,  -32,   572,   1333,  2018,  2355,  2186, 1242,
    -462,  -2748, -5306, -7553, -8741, -8161, -5216, 36,    7015, 14937,
    22856, 29634, 33948, 35442, 33948, 29634, 22856, 14937, 7015, 36,
    -5216, -8161, -8741, -7553, -5306, -2748, -462,  1242,  2186, 2355,
    2018,  1333,  572,   -32,   -356,  -380,  -228};
/* length = 47 */

/* For 48k -> 8k (M=6): stronger LPF (~3.2-3.6kHz-ish, telephony-like) */
static const int16_t s_fir_q15_m6[] = {
    110,  155,   214,   281,   344,   387,   388,   326,   180,   -64,   -410,
    -841, -1317, -1776, -2138, -2312, -2201, -1714, -779,  619,   2411,  4492,
    6717, 8908,  10873, 12426, 13405, 13688, 13405, 12426, 10873, 8908,  6717,
    4492, 2411,  619,   -779,  -1714, -2201, -2312, -2138, -1776, -1317, -841,
    -410, -64,   180,   326,   388,   387,   344,   281,   214,   155,   110};
/* length = 55 */

static int     audio_decim_drv_set_mode_(audio_decim_drv_t*              dev,
                                         const audio_decim_drv_config_t* cfg);
static int16_t audio_decim_drv_sat16_(int32_t x);
static int     audio_decim_drv_box_decimate_(audio_decim_drv_t* dev,
                                             const int16_t* in, int in_len,
                                             int16_t* out, int out_len);
static int     audio_decim_drv_fir_process_block_(audio_decim_drv_t* dev,
                                                  const int16_t* in, int in_len,
                                                  int16_t* out);

int audio_decim_drv_open(audio_decim_drv_t*              dev,
                         const audio_decim_drv_config_t* cfg)
{
    if (NULL == dev || NULL == cfg)
    {
        return AUDIO_DECIM_DRV_ERROR;
    }

    memset(dev, 0, sizeof(*dev));
    dev->cfg = *cfg;

    if (audio_decim_drv_set_mode_(dev, cfg) != AUDIO_DECIM_DRV_OK)
    {
        BASE_LOG(cfg->log, BASE_LOG_ERROR, "invalid decimator config");
        return AUDIO_DECIM_DRV_ERROR;
    }

    dev->in_fill     = 0;
    dev->initialized = true;

    BASE_LOG(cfg->log, BASE_LOG_INFO, "open: out_rate=%s filter=%s",
             (cfg->out_rate == AUDIO_DECIM_DRV_RATE_16KHZ) ? "16k" : "8k",
             (cfg->filter == AUDIO_DECIM_DRV_FILTER_BOX_ONLY) ? "box"
                                                              : "box+fir");

    return AUDIO_DECIM_DRV_OK;
}

int audio_decim_drv_close(audio_decim_drv_t* dev)
{
    if (NULL == dev)
    {
        return AUDIO_DECIM_DRV_ERROR;
    }

    dev->initialized = false;
    dev->in_fill     = 0;
    dev->fir_hist_wr = 0;
    memset(dev->fir_hist, 0, sizeof(dev->fir_hist));

    return AUDIO_DECIM_DRV_OK;
}

int audio_decim_drv_push_256(audio_decim_drv_t* dev, const int16_t* in_256)
{
    if (NULL == dev || NULL == in_256 || false == dev->initialized)
    {
        return AUDIO_DECIM_DRV_ERROR;
    }

    /* Need 256*factor samples total before we can pop one 256 output block */
    const int need_in = AUDIO_DECIM_DRV_BLOCK_LEN * dev->decim_factor;

    /* If buffer is already full, caller should pop first; avoid overwrite */
    if (dev->in_fill > (need_in - AUDIO_DECIM_DRV_BLOCK_LEN))
    {
        return AUDIO_DECIM_DRV_ERROR;
    }

    memcpy(&dev->in_buf[dev->in_fill], in_256,
           AUDIO_DECIM_DRV_BLOCK_LEN * sizeof(int16_t));
    dev->in_fill += AUDIO_DECIM_DRV_BLOCK_LEN;

    return AUDIO_DECIM_DRV_OK;
}

int audio_decim_drv_pop_256(audio_decim_drv_t* dev, int16_t* out_256)
{
    if (NULL == dev || NULL == out_256 || false == dev->initialized)
    {
        return AUDIO_DECIM_DRV_ERROR;
    }

    const int need_in = AUDIO_DECIM_DRV_BLOCK_LEN * dev->decim_factor;

    /* Non-blocking: not enough buffered yet */
    if (dev->in_fill < need_in)
    {
        return AUDIO_DECIM_DRV_ERROR;
    }

    /* Stage 1: BOX decimation (cheap anti-alias baseline) */
    int16_t tmp_256[AUDIO_DECIM_DRV_BLOCK_LEN];
    if (audio_decim_drv_box_decimate_(dev, dev->in_buf, need_in, tmp_256,
                                      AUDIO_DECIM_DRV_BLOCK_LEN) !=
        AUDIO_DECIM_DRV_OK)
    {
        return AUDIO_DECIM_DRV_ERROR;
    }

    /* Stage 2: optional FIR "cleanup" */
    if (dev->cfg.filter == AUDIO_DECIM_DRV_FILTER_BOX_PLUS_FIR)
    {
        if (audio_decim_drv_fir_process_block_(dev, tmp_256,
                                               AUDIO_DECIM_DRV_BLOCK_LEN,
                                               out_256) != AUDIO_DECIM_DRV_OK)
        {
            return AUDIO_DECIM_DRV_ERROR;
        }
    }
    else
    {
        memcpy(out_256, tmp_256, AUDIO_DECIM_DRV_BLOCK_LEN * sizeof(int16_t));
    }

    /* Consume input */
    dev->in_fill = 0;

    return AUDIO_DECIM_DRV_OK;
}

/* ###### Private functions implementation ###### */

static int audio_decim_drv_set_mode_(audio_decim_drv_t*              dev,
                                     const audio_decim_drv_config_t* cfg)
{
    if (NULL == dev || NULL == cfg)
    {
        return AUDIO_DECIM_DRV_ERROR;
    }

    if (cfg->out_rate == AUDIO_DECIM_DRV_RATE_16KHZ)
    {
        dev->decim_factor = 3;

        if (cfg->filter == AUDIO_DECIM_DRV_FILTER_BOX_PLUS_FIR)
        {
            dev->fir_len =
                (int)(sizeof(s_fir_q15_m3) / sizeof(s_fir_q15_m3[0]));
        }
        else
        {
            dev->fir_len = 0;
        }
    }
    else if (cfg->out_rate == AUDIO_DECIM_DRV_RATE_8KHZ)
    {
        dev->decim_factor = 6;

        if (cfg->filter == AUDIO_DECIM_DRV_FILTER_BOX_PLUS_FIR)
        {
            dev->fir_len =
                (int)(sizeof(s_fir_q15_m6) / sizeof(s_fir_q15_m6[0]));
        }
        else
        {
            dev->fir_len = 0;
        }
    }
    else
    {
        return AUDIO_DECIM_DRV_ERROR;
    }

    if (dev->fir_len > AUDIO_DECIM_DRV_FIR_MAX_LEN)
    {
        return AUDIO_DECIM_DRV_ERROR;
    }

    /* FIR history uses len-1 samples */
    dev->fir_hist_len = (dev->fir_len > 0) ? (dev->fir_len - 1) : 0;
    dev->fir_hist_wr  = 0;
    memset(dev->fir_hist, 0, sizeof(dev->fir_hist));

    return AUDIO_DECIM_DRV_OK;
}

static int16_t audio_decim_drv_sat16_(int32_t x)
{
    if (x > 32767)
    {
        return 32767;
    }
    if (x < -32768)
    {
        return -32768;
    }
    return (int16_t)x;
}

static int audio_decim_drv_box_decimate_(audio_decim_drv_t* dev,
                                         const int16_t* in, int in_len,
                                         int16_t* out, int out_len)
{
    (void)dev;

    if (NULL == in || NULL == out)
    {
        return AUDIO_DECIM_DRV_ERROR;
    }

    /* Expect in_len == out_len * decim_factor */
    if (in_len <= 0 || out_len <= 0)
    {
        return AUDIO_DECIM_DRV_ERROR;
    }

    /* Moving-sum box over exactly M samples, output 1 sample per group */
    const int M = (in_len / out_len);

    if ((out_len * M) != in_len)
    {
        return AUDIO_DECIM_DRV_ERROR;
    }

    int idx = 0;
    for (int i = 0; i < out_len; i++)
    {
        int32_t sum = 0;
        for (int k = 0; k < M; k++)
        {
            sum += (int32_t)in[idx++];
        }

        /* average */
        int32_t y = sum / M;
        out[i]    = audio_decim_drv_sat16_(y);
    }

    return AUDIO_DECIM_DRV_OK;
}

static int audio_decim_drv_fir_process_block_(audio_decim_drv_t* dev,
                                              const int16_t* in, int in_len,
                                              int16_t* out)
{
    if (NULL == dev || NULL == in || NULL == out)
    {
        return AUDIO_DECIM_DRV_ERROR;
    }

    if (dev->fir_len == 0)
    {
        memcpy(out, in, in_len * sizeof(int16_t));
        return AUDIO_DECIM_DRV_OK;
    }

    const int16_t* h = NULL;
    if (dev->decim_factor == 3)
    {
        h = s_fir_q15_m3;
    }
    else
    {
        h = s_fir_q15_m6;
    }

    const int L = dev->fir_len;
    const int H = dev->fir_hist_len;

    /* For each sample: y[n] = sum_{k=0..L-1} h[k] * x[n-k] */
    for (int n = 0; n < in_len; n++)
    {
        /* write new sample into circular history */
        if (H > 0)
        {
            dev->fir_hist[dev->fir_hist_wr] = in[n];
            dev->fir_hist_wr++;
            if (dev->fir_hist_wr >= H)
            {
                dev->fir_hist_wr = 0;
            }
        }

        int64_t acc = 0;

        /* current sample is x[n] */
        acc += (int64_t)h[0] * (int64_t)in[n];

        /* past samples x[n-1..n-(L-1)] come from history */
        for (int k = 1; k < L; k++)
        {
            int16_t xnk = 0;

            if (H > 0)
            {
                /* history index for x[n-k] */
                int idx = dev->fir_hist_wr - k;
                while (idx < 0)
                {
                    idx += H;
                }

                xnk = dev->fir_hist[idx];
            }

            acc += (int64_t)h[k] * (int64_t)xnk;
        }

        /* Q15 -> int16 */
        int32_t y = (int32_t)(acc >> 15);
        out[n]    = audio_decim_drv_sat16_(y);
    }

    return AUDIO_DECIM_DRV_OK;
}
