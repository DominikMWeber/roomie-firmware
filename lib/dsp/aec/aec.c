/** @file aec.c
 *
 * @brief Acoustic echo cancellation wrapper around SpeexDSP (mdf.c +
 * preprocess.c).
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

/* ###### Includes ###### */
#include "aec.h"
#include <string.h>

/* ###### Public function implementation ###### */
int aec_open(aec_t* dev, const aec_config_t* cfg)
{
    if (dev == NULL || cfg == NULL)
    {
        return AEC_ERROR;
    }

    if (cfg->frame_size <= 0 || cfg->sample_rate_hz <= 0 ||
        cfg->filter_length <= 0)
    {
        BASE_LOG(cfg->log, BASE_LOG_ERROR, "aec: invalid config");
        return AEC_ERROR;
    }

    memset(dev, 0, sizeof(*dev));
    dev->log = cfg->log;

    dev->echo_state =
        speex_echo_state_init(cfg->frame_size, cfg->filter_length);
    if (dev->echo_state == NULL)
    {
        BASE_LOG(dev->log, BASE_LOG_ERROR, "aec: speex_echo_state_init failed");
        return AEC_ERROR;
    }

    int sampling_rate = cfg->sample_rate_hz;
    speex_echo_ctl(dev->echo_state, SPEEX_ECHO_SET_SAMPLING_RATE,
                   &sampling_rate);

    dev->preprocess_state = NULL;
    if (cfg->enable_residual_suppression == true)
    {
        dev->preprocess_state =
            speex_preprocess_state_init(cfg->frame_size, cfg->sample_rate_hz);
        if (dev->preprocess_state == NULL)
        {
            BASE_LOG(dev->log, BASE_LOG_ERROR,
                     "aec: speex_preprocess_state_init failed");
            speex_echo_state_destroy(dev->echo_state);
            dev->echo_state = NULL;
            return AEC_ERROR;
        }

        speex_preprocess_ctl(dev->preprocess_state,
                             SPEEX_PREPROCESS_SET_ECHO_STATE, dev->echo_state);

        /* Deliberately off: this module is scoped to echo cancellation, not
         * general noise reduction. Leave denoise/AGC/VAD as future tuning
         * knobs. */
        int off = 0;
        speex_preprocess_ctl(dev->preprocess_state,
                             SPEEX_PREPROCESS_SET_DENOISE, &off);
        speex_preprocess_ctl(dev->preprocess_state, SPEEX_PREPROCESS_SET_AGC,
                             &off);
        speex_preprocess_ctl(dev->preprocess_state, SPEEX_PREPROCESS_SET_VAD,
                             &off);
    }

    dev->frame_size  = cfg->frame_size;
    dev->initialized = true;

    BASE_LOG(dev->log, BASE_LOG_INFO,
             "aec: opened (frame_size=%d, filter_length=%d, "
             "residual_suppression=%s)",
             cfg->frame_size, cfg->filter_length,
             cfg->enable_residual_suppression ? "on" : "off");

    return AEC_OK;
}

int aec_process(aec_t* dev, const int16_t* mic_in, const int16_t* far_end_ref,
                int16_t* out)
{
    if (dev == NULL || dev->initialized == false || mic_in == NULL ||
        far_end_ref == NULL || out == NULL)
    {
        return AEC_ERROR;
    }

    speex_echo_cancellation(dev->echo_state, mic_in, far_end_ref, out);

    if (dev->preprocess_state != NULL)
    {
        speex_preprocess_run(dev->preprocess_state,
                             out); // in-place; VAD return value unused
    }

    return AEC_OK;
}

void aec_close(aec_t* dev)
{
    if (dev == NULL)
    {
        return;
    }

    if (dev->preprocess_state != NULL)
    {
        speex_preprocess_state_destroy(dev->preprocess_state);
        dev->preprocess_state = NULL;
    }

    if (dev->echo_state != NULL)
    {
        speex_echo_state_destroy(dev->echo_state);
        dev->echo_state = NULL;
    }

    dev->initialized = false;
}

/*** end of file ***/
