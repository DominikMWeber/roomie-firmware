/** @file rgb_pwm_drv.c
 *
 * @brief Discrete (3-wire) RGB LED driver using ESP-IDF LEDC PWM.
 *
 * @details
 * Implementation for non-addressable RGB LEDs with separate R/G/B pins.
 * Uses one LEDC timer and three LEDC channels and offers an optional pulsing
 * animation via esp_timer.
 *
 * Electrical assumption: common-anode / active-low LED wiring (values are
 * inverted internally so 0 = off and 255 = full brightness).
 *
 * @par COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */
/* ###### Includes ###### */
#include "rgb_pwm_drv.h"
#include "driver/ledc.h"

/* ###### Private defines ###### */

/* ###### Private functions ###### */
static int  rgb_pwm_set_pwm(uint8_t r, uint8_t g, uint8_t b);
static void rgb_pwm_timer_callback(void* arg);

/* ###### Private variables ###### */
static const uint32_t PWM_FREQ_HZ = 5000; // High frequency to avoid flicker.
static const ledc_timer_bit_t PWM_RES_BITS =
    LEDC_TIMER_8_BIT; // 8-bit resolution = 256 brightness steps.
static const uint64_t TIMER_PERIOD_US = 50000; // Update animation every 50ms.
static const uint16_t PULSE_COUNT_LIMIT =
    230; // Don't use maximum of 255 since it will overflow with the increment.

/* Singleton instance pointer */
static rgb_pwm_drv_t* g_rgb_pwm_instance = NULL;

/* ###### Public function implementation ###### */
int rgb_pwm_open(rgb_pwm_drv_t* dev, const rgb_pwm_drv_config_t* cfg)
{
    if (NULL == dev || NULL == cfg)
    {
        return RGB_PWM_DRV_ERROR;
    }

    /* Check if already initialized (singleton pattern) */
    if (NULL != g_rgb_pwm_instance)
    {
        BASE_LOG(cfg->log, BASE_LOG_ERROR,
                 "RGB LED driver already initialized");
        return RGB_PWM_DRV_ERROR;
    }

    /* Initialize spinlock */
    dev->mutex = (portMUX_TYPE)portMUX_INITIALIZER_UNLOCKED;

    /* Channel assignment: R=LEDC_CHANNEL_0, G=LEDC_CHANNEL_1, B=LEDC_CHANNEL_2
     * (all share LEDC_TIMER_0) */
    dev->channel_r = LEDC_CHANNEL_0;
    dev->channel_g = LEDC_CHANNEL_1;
    dev->channel_b = LEDC_CHANNEL_2;

    /* LEDC timer setup - shared across all three RGB channels */
    ledc_timer_config_t ledc_timer = {.speed_mode      = LEDC_LOW_SPEED_MODE,
                                      .duty_resolution = PWM_RES_BITS,
                                      .timer_num       = LEDC_TIMER_0,
                                      .freq_hz         = PWM_FREQ_HZ,
                                      .clk_cfg         = LEDC_AUTO_CLK};

    if (ledc_timer_config(&ledc_timer) != ESP_OK)
    {
        BASE_LOG(cfg->log, BASE_LOG_ERROR,
                 "Failed configuring LEDC timer 0 (freq=%d Hz, res=%d bits)",
                 PWM_FREQ_HZ, PWM_RES_BITS);

        return RGB_PWM_DRV_ERROR;
    }

    /* LEDC channel setup for RGB pins */
    ledc_channel_config_t ledc_channel_r = {.gpio_num   = cfg->red_pin,
                                            .speed_mode = LEDC_LOW_SPEED_MODE,
                                            .channel    = LEDC_CHANNEL_0,
                                            .intr_type  = LEDC_INTR_DISABLE,
                                            .timer_sel  = LEDC_TIMER_0,
                                            .duty       = 0,
                                            .hpoint     = 0};

    ledc_channel_config_t ledc_channel_g = {.gpio_num   = cfg->green_pin,
                                            .speed_mode = LEDC_LOW_SPEED_MODE,
                                            .channel    = LEDC_CHANNEL_1,
                                            .intr_type  = LEDC_INTR_DISABLE,
                                            .timer_sel  = LEDC_TIMER_0,
                                            .duty       = 0,
                                            .hpoint     = 0};

    ledc_channel_config_t ledc_channel_b = {.gpio_num   = cfg->blue_pin,
                                            .speed_mode = LEDC_LOW_SPEED_MODE,
                                            .channel    = LEDC_CHANNEL_2,
                                            .intr_type  = LEDC_INTR_DISABLE,
                                            .timer_sel  = LEDC_TIMER_0,
                                            .duty       = 0,
                                            .hpoint     = 0};

    if (ledc_channel_config(&ledc_channel_r) != ESP_OK)
    {
        BASE_LOG(cfg->log, BASE_LOG_ERROR,
                 "Failed configuring LEDC channel 0 (red, GPIO=%d)",
                 cfg->red_pin);

        return RGB_PWM_DRV_ERROR;
    }

    if (ledc_channel_config(&ledc_channel_g) != ESP_OK)
    {
        BASE_LOG(cfg->log, BASE_LOG_ERROR,
                 "Failed configuring LEDC channel 1 (green, GPIO=%d)",
                 cfg->green_pin);

        return RGB_PWM_DRV_ERROR;
    }

    if (ledc_channel_config(&ledc_channel_b) != ESP_OK)
    {
        BASE_LOG(cfg->log, BASE_LOG_ERROR,
                 "Failed configuring LEDC channel 2 (blue, GPIO=%d)",
                 cfg->blue_pin);

        return RGB_PWM_DRV_ERROR;
    }

    if (rgb_pwm_set_pwm(0, 0, 0) != RGB_PWM_DRV_OK)
    {
        BASE_LOG(cfg->log, BASE_LOG_ERROR,
                 "Failed initializing LED PWM (set to off)");

        return RGB_PWM_DRV_ERROR;
    }

    /* Animation state defaults */
    dev->pulse_brightness  = 0;
    dev->animation_enabled = false;

    dev->pulse_color_r = 0;
    dev->pulse_color_g = 0;
    dev->pulse_color_b = 0;

    /* Timer setup */
    esp_timer_create_args_t timer_args = {.callback = &rgb_pwm_timer_callback,
                                          .arg      = dev,
                                          .name     = "rgb_pwm_timer"};

    if (esp_timer_create(&timer_args, &dev->timer_handle) != ESP_OK)
    {
        BASE_LOG(cfg->log, BASE_LOG_ERROR,
                 "Failed creating timer instance (period=%llu us)",
                 TIMER_PERIOD_US);

        return RGB_PWM_DRV_ERROR;
    }

    if (esp_timer_start_periodic(dev->timer_handle, TIMER_PERIOD_US) != ESP_OK)
    {
        esp_timer_delete(dev->timer_handle);

        BASE_LOG(cfg->log, BASE_LOG_ERROR,
                 "Failed starting periodic timer (period=%llu us)",
                 TIMER_PERIOD_US);

        return RGB_PWM_DRV_ERROR;
    }

    g_rgb_pwm_instance = dev;

    BASE_LOG(cfg->log, BASE_LOG_INFO,
             "open: R=%d, G=%d, B=%d (PWM: %d Hz, %d-bit)", cfg->red_pin,
             cfg->green_pin, cfg->blue_pin, PWM_FREQ_HZ, 8);

    return RGB_PWM_DRV_OK;
}

int rgb_pwm_close(rgb_pwm_drv_t* dev)
{
    if (NULL == dev)
    {
        return RGB_PWM_DRV_ERROR;
    }

    /* Stop and delete the timer */
    if (NULL != dev->timer_handle)
    {
        if (esp_timer_stop(dev->timer_handle) != ESP_OK)
        {
            BASE_LOG(dev->log, BASE_LOG_ERROR,
                     "close: Failed stopping timer instance");

            return RGB_PWM_DRV_ERROR;
        }

        if (esp_timer_delete(dev->timer_handle) != ESP_OK)
        {
            BASE_LOG(dev->log, BASE_LOG_ERROR,
                     "close: Failed deleting timer instance");

            return RGB_PWM_DRV_ERROR;
        }

        dev->timer_handle = NULL;
    }

    /* Turn off all LEDs */
    if (rgb_pwm_set_pwm(0, 0, 0) != RGB_PWM_DRV_OK)
    {
        BASE_LOG(dev->log, BASE_LOG_ERROR, "close: Failed turning off LEDs");

        return RGB_PWM_DRV_ERROR;
    }

    g_rgb_pwm_instance = NULL;

    BASE_LOG(dev->log, BASE_LOG_INFO, "close: RGB LED driver closed");

    return RGB_PWM_DRV_OK;
}

int rgb_pwm_update(rgb_pwm_drv_t* dev)
{
    if (NULL == dev)
    {
        return RGB_PWM_DRV_ERROR;
    }

    /*
    NOTE:
    The device struct is also accessed by the timer interrupt routine, which
    updates the LED state variables. To avoid race conditions, this section is
    blocked by a mutex (= interrupts blocked, atomic access).
    */
    portENTER_CRITICAL(&dev->mutex);

    bool     local_animation_enabled = dev->animation_enabled;
    uint16_t local_pulse_brightness  = dev->pulse_brightness;
    uint8_t  color_r                 = dev->pulse_color_r;
    uint8_t  color_g                 = dev->pulse_color_g;
    uint8_t  color_b                 = dev->pulse_color_b;

    portEXIT_CRITICAL(&dev->mutex);

    if (true == local_animation_enabled)
    {
        /*
        NOTE:
        Be aware that local_pulse_brightness and PULSE_COUNT_LIMIT may contain
        values outside the range of uint8_t. Since both values are used to scale
        the color between 0 and 1 the result will still fit into a uint8_t.
        */
        uint8_t r = (local_pulse_brightness * color_r) / PULSE_COUNT_LIMIT;
        uint8_t g = (local_pulse_brightness * color_g) / PULSE_COUNT_LIMIT;
        uint8_t b = (local_pulse_brightness * color_b) / PULSE_COUNT_LIMIT;

        return rgb_pwm_set_pwm(r, g, b);
    }
    else
    {
        /* Always on: full target color */
        return rgb_pwm_set_pwm(color_r, color_g, color_b);
    }
}

int rgb_pwm_set_pulse_interval(rgb_pwm_drv_t* dev, uint32_t interval_ms)
{
    if (NULL == dev)
    {
        return RGB_PWM_DRV_ERROR;
    }

    /* Aquire spinlock to avoid race conditions. See comment above. */
    portENTER_CRITICAL(&dev->mutex);

    if (RGB_PWM_PULSE_INTERVAL_ALWAYS_ON == interval_ms)
    {
        dev->animation_enabled = false;
    }
    else
    {
        dev->animation_enabled = true;

        /* Calculate pulse increment based on the defined timing constants. */
        float pulse_increment_f =
            (((float)TIMER_PERIOD_US / 1000.0f) / ((float)interval_ms)) *
            PULSE_COUNT_LIMIT;
        dev->pulse_increment = (uint8_t)pulse_increment_f;

        BASE_LOG(dev->log, BASE_LOG_DEBUG,
                 "set_pulse_interval: %u ms -> increment=%u", interval_ms,
                 dev->pulse_increment);
    }

    portEXIT_CRITICAL(&dev->mutex);

    return RGB_PWM_DRV_OK;
}

int rgb_pwm_set_color(rgb_pwm_drv_t* dev, uint8_t r, uint8_t g, uint8_t b)
{
    if (NULL == dev)
    {
        return RGB_PWM_DRV_ERROR;
    }

    /* Aquire spinlock to avoid race conditions. See comment above. */
    portENTER_CRITICAL(&dev->mutex);
    dev->pulse_color_r = r;
    dev->pulse_color_g = g;
    dev->pulse_color_b = b;
    portEXIT_CRITICAL(&dev->mutex);

    return RGB_PWM_DRV_OK;
}

int rgb_pwm_force_off(rgb_pwm_drv_t* dev)
{
    if (NULL == dev)
    {
        return RGB_PWM_DRV_ERROR;
    }

    /* Aquire spinlock to avoid race conditions. See comment above. */
    portENTER_CRITICAL(&dev->mutex);
    dev->animation_enabled = false;
    dev->pulse_color_r     = 0;
    dev->pulse_color_g     = 0;
    dev->pulse_color_b     = 0;
    portEXIT_CRITICAL(&dev->mutex);

    if (rgb_pwm_set_pwm(0, 0, 0) != RGB_PWM_DRV_OK)
    {
        return RGB_PWM_DRV_ERROR;
    }

    return RGB_PWM_DRV_OK;
}

/* ###### Private functions implementation ###### */
/**
 * @brief Sets the PWM duty cycle for RGB LED channels.
 *
 * @param[in]  r   Red value (0-255)
 * @param[in]  g   Green value (0-255)
 * @param[in]  b   Blue value (0-255)
 *
 * @return  RGB_PWM_DRV_OK on success, RGB_PWM_DRV_ERROR on failure
 */
static int rgb_pwm_set_pwm(uint8_t r, uint8_t g, uint8_t b)
{
    /* Invert values: 0 = full brightness, 255 = off (common anode LED) */
    /* Use (1 << 8) = 256 for fully off instead of 255 to ensure 100% duty */
    uint32_t duty_r = (r == 0) ? (1 << PWM_RES_BITS) : (255 - r);
    uint32_t duty_g = (g == 0) ? (1 << PWM_RES_BITS) : (255 - g);
    uint32_t duty_b = (b == 0) ? (1 << PWM_RES_BITS) : (255 - b);

    if (ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, duty_r) != ESP_OK)
    {
        return RGB_PWM_DRV_ERROR;
    }
    if (ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0) != ESP_OK)
    {
        return RGB_PWM_DRV_ERROR;
    }

    if (ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_1, duty_g) != ESP_OK)
    {
        return RGB_PWM_DRV_ERROR;
    }
    if (ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_1) != ESP_OK)
    {
        return RGB_PWM_DRV_ERROR;
    }

    if (ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_2, duty_b) != ESP_OK)
    {
        return RGB_PWM_DRV_ERROR;
    }
    if (ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_2) != ESP_OK)
    {
        return RGB_PWM_DRV_ERROR;
    }

    return RGB_PWM_DRV_OK;
}

static void rgb_pwm_timer_callback(void* arg)
{
    rgb_pwm_drv_t* dev = (rgb_pwm_drv_t*)arg;

    /* Aquire spinlock to avoid race conditions. See comment above. */
    portENTER_CRITICAL(&dev->mutex);

    if (true == dev->animation_enabled)
    {
        dev->pulse_brightness += dev->pulse_increment;
        if (0 >= dev->pulse_brightness ||
            PULSE_COUNT_LIMIT <= dev->pulse_brightness)
        {
            dev->pulse_increment = -dev->pulse_increment;
            dev->pulse_brightness += dev->pulse_increment;
        }
    }

    portEXIT_CRITICAL(&dev->mutex);
}
