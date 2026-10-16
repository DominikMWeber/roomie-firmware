/** @file aec_off.c
 *
 * @brief Acoustic echo cancellation backend: off (raw mic passthrough).
 * Compiled only if ROOMIE_AEC_BACKEND == 0. Keeps the ec_* API and the
 * caller's timing instrumentation identical to the real backends, e.g. as a
 * baseline for A/B tests.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

/* ###### Includes ###### */
#include "aec.h"

#if ROOMIE_AEC_BACKEND == 0 // off

#include <string.h>

/* ###### Public function implementation ###### */
int ec_open(ec_t* dev, const ec_config_t* cfg)
{
    if (dev == NULL || cfg == NULL || cfg->frame_size <= 0)
    {
        return EC_ERROR;
    }

    memset(dev, 0, sizeof(*dev));
    dev->log         = cfg->log;
    dev->frame_size  = cfg->frame_size;
    dev->initialized = true;

    BASE_LOG(dev->log, BASE_LOG_INFO, "aec: off (raw mic passthrough)");

    return EC_OK;
}

int ec_process(ec_t* dev, const int16_t* mic_in, const int16_t* far_end_ref,
               int16_t* out)
{
    (void)far_end_ref;

    if (dev == NULL || dev->initialized == false || mic_in == NULL ||
        out == NULL)
    {
        return EC_ERROR;
    }

    memcpy(out, mic_in, (size_t)dev->frame_size * sizeof(int16_t));

    return EC_OK;
}

void ec_close(ec_t* dev)
{
    if (dev == NULL)
    {
        return;
    }

    dev->initialized = false;
}

#endif /* ROOMIE_AEC_BACKEND == 0 */

/*** end of file ***/
