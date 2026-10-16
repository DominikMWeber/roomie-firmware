/** @file aec_esp_sr.c
 *
 * @brief Acoustic echo cancellation backend: ESP-SR (esp_aec.h, prebuilt
 * library from the espressif/esp-sr component). Compiled only if
 * ROOMIE_AEC_BACKEND == 1.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

/* ###### Includes ###### */
#include "aec.h"

#if ROOMIE_AEC_BACKEND == 1 // ESP-SR

#include <esp_heap_caps.h>
#include <string.h>

/* ###### Private defines ###### */
#define EC_ESP_SR_BUF_ALIGN 16 ///< ESP-SR wants aligned sample buffers
#define EC_ESP_SR_MEM_CAPS                                                     \
    (MALLOC_CAP_INTERNAL |                                                     \
     MALLOC_CAP_8BIT) ///< Internal RAM: AEC state + buffers are touched every
                      ///< frame, PSRAM would cost CPU time.

/* ###### Private functions ###### */

/**
 * @brief Frees the aligned sample buffers (NULL-safe).
 */
static void _ec_free_buffers(ec_t* dev)
{
    heap_caps_free(dev->mic_buf);
    heap_caps_free(dev->ref_buf);
    heap_caps_free(dev->out_buf);
    dev->mic_buf = NULL;
    dev->ref_buf = NULL;
    dev->out_buf = NULL;
}

/* ###### Public function implementation ###### */
int ec_open(ec_t* dev, const ec_config_t* cfg)
{
    if (dev == NULL || cfg == NULL)
    {
        return EC_ERROR;
    }

    if (cfg->frame_size <= 0 || cfg->sample_rate_hz <= 0 ||
        cfg->filter_length <= 0)
    {
        BASE_LOG(cfg->log, BASE_LOG_ERROR, "aec: invalid config");
        return EC_ERROR;
    }

    memset(dev, 0, sizeof(*dev));
    dev->log = cfg->log;

    aec_config_t sr_cfg = {
        .mic_num       = 1,
        .ref_num       = 1,
        .out_num       = 1,
        .filter_length = cfg->filter_length,
        .sample_rate   = cfg->sample_rate_hz,
        .caps          = EC_ESP_SR_MEM_CAPS,
        .mode          = cfg->mode,
        .nlp_level     = AEC_NLP_LEVEL_AGGR, // only applied in FD modes (which
                                             // ec_open() refuses, chunk size)
    };

    dev->handle = aec_create_from_config(&sr_cfg);
    if (dev->handle == NULL)
    {
        BASE_LOG(dev->log, BASE_LOG_ERROR, "aec: aec_create_from_config failed");
        return EC_ERROR;
    }

    /* Our pipeline hands over exactly one frame_size frame per call -- no
     * re-chunking implemented, so refuse (-> caller's raw mic passthrough)
     * rather than silently process the wrong amount of samples. */
    const int chunk_size = aec_get_chunksize(dev->handle);
    if (chunk_size != cfg->frame_size)
    {
        BASE_LOG(dev->log, BASE_LOG_ERROR,
                 "aec: ESP-SR chunk size %d != frame_size %d", chunk_size,
                 cfg->frame_size);
        aec_destroy(dev->handle);
        dev->handle = NULL;
        return EC_ERROR;
    }

    const size_t buf_bytes = (size_t)cfg->frame_size * sizeof(int16_t);
    dev->mic_buf = heap_caps_aligned_alloc(EC_ESP_SR_BUF_ALIGN, buf_bytes,
                                           EC_ESP_SR_MEM_CAPS);
    dev->ref_buf = heap_caps_aligned_alloc(EC_ESP_SR_BUF_ALIGN, buf_bytes,
                                           EC_ESP_SR_MEM_CAPS);
    dev->out_buf = heap_caps_aligned_alloc(EC_ESP_SR_BUF_ALIGN, buf_bytes,
                                           EC_ESP_SR_MEM_CAPS);
    if (dev->mic_buf == NULL || dev->ref_buf == NULL || dev->out_buf == NULL)
    {
        BASE_LOG(dev->log, BASE_LOG_ERROR, "aec: buffer allocation failed");
        _ec_free_buffers(dev);
        aec_destroy(dev->handle);
        dev->handle = NULL;
        return EC_ERROR;
    }

    dev->frame_size  = cfg->frame_size;
    dev->initialized = true;

    BASE_LOG(dev->log, BASE_LOG_INFO,
             "aec: opened esp-sr (chunk_size=%d, filter_length=%d, mode=%s)",
             chunk_size, cfg->filter_length, aec_get_mode_string(cfg->mode));

    return EC_OK;
}

int ec_process(ec_t* dev, const int16_t* mic_in, const int16_t* far_end_ref,
               int16_t* out)
{
    if (dev == NULL || dev->initialized == false || mic_in == NULL ||
        far_end_ref == NULL || out == NULL)
    {
        return EC_ERROR;
    }

    const size_t buf_bytes = (size_t)dev->frame_size * sizeof(int16_t);

    /* ESP-SR takes non-const, aligned buffers -> copy in/out. */
    memcpy(dev->mic_buf, mic_in, buf_bytes);
    memcpy(dev->ref_buf, far_end_ref, buf_bytes);

    /* aec_process(), NOT aec_linear_process(): in VOIP mode at 16 kHz,
     * aec_linear_process() calls esp_voip_process_api() twice at 128-sample
     * offsets, but each call already consumes a full 256-sample frame -- the
     * second call reads 128 samples past mic/ref and writes 128 samples past
     * out (heap corruption, found via guard bytes). aec_process() makes a
     * single call. VOIP's NLP is built in, so this is the full pipeline. */
    aec_process(dev->handle, dev->mic_buf, dev->ref_buf, dev->out_buf);

    memcpy(out, dev->out_buf, buf_bytes);

    return EC_OK;
}

void ec_close(ec_t* dev)
{
    if (dev == NULL)
    {
        return;
    }

    if (dev->handle != NULL)
    {
        aec_destroy(dev->handle);
        dev->handle = NULL;
    }

    _ec_free_buffers(dev);

    dev->initialized = false;
}

#endif /* ROOMIE_AEC_BACKEND == 1 */

/*** end of file ***/
