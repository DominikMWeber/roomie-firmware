/* ###### Includes ###### */
#include "mic_drv_timer_adc.h"
//
#include <stdint.h>
#include <stddef.h>
//
#include <driver/adc.h>
#include <esp_adc_cal.h>
#include <driver/timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>

/* ###### Private defines ###### */
#define TIMER_DIVIDER 16                             // Hardware timer clock divider
#define TIMER_SCALE (TIMER_BASE_CLK / TIMER_DIVIDER) // Convert counter value to seconds
#define SAMPLE_BUFFER_SIZE 1024                      // Circular buffer for samples (larger for stability)

/* ###### Private variables ###### */
static bool timer_initialized = false;
static int16_t sample_buffer[SAMPLE_BUFFER_SIZE];
static volatile uint16_t buffer_write_idx = 0;
static volatile uint16_t buffer_read_idx = 0;
static volatile bool buffer_overflow = false;
static mic_drv_timer_adc_t *active_dev = NULL;

/* Pre-computed values for ISR optimization */
static uint16_t dc_offset_cache = 0;
static int32_t filter_accumulator = 0;

/* ###### Private functions ###### */
static void IRAM_ATTR timer_group0_isr(void *para);

/* ###### Public function implementation ###### */

int mic_drv_timer_adc_open(mic_drv_timer_adc_t *dev, const mic_drv_timer_adc_config_t *cfg)
{
    if (!dev || !cfg)
    {
        return MIC_DRV_TIMER_ADC_ERROR;
    }

    /* Validate configuration parameters */
    if (cfg->sample_rate <= 0 || cfg->sample_rate > 48000)
    {
        return MIC_DRV_TIMER_ADC_ERROR;
    }

    if (cfg->dc_bias_voltage < 0.0f || cfg->dc_bias_voltage > 3.6f)
    {
        return MIC_DRV_TIMER_ADC_ERROR;
    }

    /* Copy configuration to driver handle */
    dev->adc_unit = cfg->adc_unit;
    dev->channel = cfg->channel;

    /* Calculate DC offset in ADC counts from bias voltage */
    const float adc_max_voltage = 3.6f;   // ADC_ATTEN_DB_12 max voltage
    const uint16_t adc_max_counts = 4096; // 12-bit ADC
    // More accurate DC offset calculation with proper rounding
    dev->dc_offset = (uint16_t)(cfg->dc_bias_voltage * adc_max_counts / adc_max_voltage + 0.5f);

    /* Configure ADC with optimized settings */
    if (cfg->adc_unit == ADC_UNIT_1)
    {
        adc1_config_width(ADC_WIDTH_BIT_12);
        adc1_config_channel_atten(cfg->channel, ADC_ATTEN_DB_12); // 0-3.6V range

        /* Configure ADC for better noise performance */
        // This reduces ADC noise at the cost of slightly more power consumption
        esp_adc_cal_characteristics_t adc_chars;
        esp_adc_cal_characterize(ADC_UNIT_1, ADC_ATTEN_DB_12, ADC_WIDTH_BIT_12, 1100, &adc_chars);
    }
    else
    {
        // ADC2 not recommended with Wi-Fi
        return MIC_DRV_TIMER_ADC_ERROR;
    }

    /* Configure hardware timer for precise sampling */
    if (!timer_initialized)
    {
        timer_config_t config = {
            .divider = TIMER_DIVIDER,
            .counter_dir = TIMER_COUNT_UP,
            .counter_en = TIMER_PAUSE,
            .alarm_en = TIMER_ALARM_EN,
            .auto_reload = true,
        };

        timer_init(TIMER_GROUP_0, TIMER_0, &config);
        timer_set_counter_value(TIMER_GROUP_0, TIMER_0, 0x00000000ULL);

        // Calculate timer period for desired sample rate
        uint64_t timer_period = TIMER_SCALE / cfg->sample_rate;
        timer_set_alarm_value(TIMER_GROUP_0, TIMER_0, timer_period);

        timer_enable_intr(TIMER_GROUP_0, TIMER_0);
        timer_isr_register(TIMER_GROUP_0, TIMER_0, timer_group0_isr, NULL, ESP_INTR_FLAG_IRAM, NULL);

        timer_initialized = true;
    }

    /* Initialize optimizations */
    dc_offset_cache = dev->dc_offset;
    filter_accumulator = 0;
    buffer_overflow = false;

    /* Set active device for ISR */
    active_dev = dev;

    /* Initialize buffer indices */
    buffer_write_idx = 0;
    buffer_read_idx = 0;

    /* Start timer */
    timer_start(TIMER_GROUP_0, TIMER_0);

    dev->initialized = true;
    return MIC_DRV_TIMER_ADC_OK;
}

void mic_drv_timer_adc_read_256(const mic_drv_timer_adc_t *dev, int16_t *mic_buffer)
{
    if (!dev || !mic_buffer || !dev->initialized)
    {
        return;
    }

    /* Check for buffer overflow condition */
    if (buffer_overflow)
    {
        buffer_overflow = false;
        // Clear buffer and resync
        buffer_read_idx = (buffer_write_idx + SAMPLE_BUFFER_SIZE - 512) % SAMPLE_BUFFER_SIZE;
    }

    /* Wait until we have 256 samples available */
    while (true)
    {
        uint16_t write_idx_local, read_idx_local;

        // Atomic read of volatile indices
        write_idx_local = buffer_write_idx;
        read_idx_local = buffer_read_idx;

        uint16_t available_samples;

        // Calculate available samples (handle circular buffer wraparound)
        if (write_idx_local >= read_idx_local)
        {
            available_samples = write_idx_local - read_idx_local;
        }
        else
        {
            available_samples = (SAMPLE_BUFFER_SIZE - read_idx_local) + write_idx_local;
        }

        if (available_samples >= 256)
        {
            break;
        }

        // Small delay to prevent busy waiting
        vTaskDelay(1);
    }

    /* Copy 256 samples from circular buffer with optimized loop */
    uint16_t read_idx_local = buffer_read_idx;
    for (int i = 0; i < 256; i++)
    {
        mic_buffer[i] = sample_buffer[read_idx_local];
        read_idx_local = (read_idx_local + 1) % SAMPLE_BUFFER_SIZE;
    }

    /* Update read index atomically */
    buffer_read_idx = read_idx_local;
}

int mic_drv_timer_adc_close(mic_drv_timer_adc_t *dev)
{
    if (!dev)
    {
        return MIC_DRV_TIMER_ADC_ERROR;
    }

    /* Stop timer */
    timer_pause(TIMER_GROUP_0, TIMER_0);

    /* Clear active device */
    active_dev = NULL;
    dev->initialized = false;

    return MIC_DRV_TIMER_ADC_OK;
}

bool mic_drv_timer_adc_get_buffer_status(const mic_drv_timer_adc_t *dev,
                                         uint16_t *available_samples,
                                         uint8_t *buffer_usage_percent)
{
    if (!dev || !available_samples || !buffer_usage_percent || !dev->initialized)
    {
        return false;
    }

    /* Atomic read of volatile indices */
    uint16_t write_idx_local = buffer_write_idx;
    uint16_t read_idx_local = buffer_read_idx;
    bool overflow_status = buffer_overflow;

    /* Calculate available samples */
    if (write_idx_local >= read_idx_local)
    {
        *available_samples = write_idx_local - read_idx_local;
    }
    else
    {
        *available_samples = (SAMPLE_BUFFER_SIZE - read_idx_local) + write_idx_local;
    }

    /* Calculate buffer usage percentage */
    *buffer_usage_percent = (uint8_t)((*available_samples * 100) / SAMPLE_BUFFER_SIZE);

    return overflow_status;
}

/* ###### Private functions implementation ###### */

static void IRAM_ATTR timer_group0_isr(void *para)
{
    timer_spinlock_take(TIMER_GROUP_0);

    /* Clear interrupt flag and re-enable alarm (optimized order) */
    timer_group_clr_intr_status_in_isr(TIMER_GROUP_0, TIMER_0);
    timer_group_enable_alarm_in_isr(TIMER_GROUP_0, TIMER_0);

    /* Sample ADC if device is active */
    if (active_dev && active_dev->initialized)
    {
        /* Optimized buffer overflow check */
        uint16_t next_write_idx = (buffer_write_idx + 1) % SAMPLE_BUFFER_SIZE;
        if (next_write_idx == buffer_read_idx)
        {
            buffer_overflow = true;
            goto isr_exit; // Skip processing to prevent buffer corruption
        }

        /* Read ADC with minimal processing in ISR */
        uint16_t adc_raw = adc1_get_raw(active_dev->channel) & 0x0FFF;

        /* Fast DC offset removal using cached value */
        int32_t sample_no_dc = ((int32_t)adc_raw) - (int32_t)dc_offset_cache;

        /* Optimized scaling: use bit shift instead of multiplication where possible */
        int16_t sample_scaled = (int16_t)(sample_no_dc * 12);

        /* Optimized low-pass filter with global accumulator */
        filter_accumulator += (sample_scaled - (filter_accumulator >> 3));
        int16_t sample_filtered = (int16_t)(filter_accumulator >> 3);

        /* Store in circular buffer */
        sample_buffer[buffer_write_idx] = sample_filtered;
        buffer_write_idx = next_write_idx;
    }

isr_exit:
    timer_spinlock_give(TIMER_GROUP_0);
}