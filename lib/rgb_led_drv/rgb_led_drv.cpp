/* ###### Includes ###### */
#include "rgb_led_drv.h"
#include <Arduino.h>

/* ###### Private defines ###### */

/* ###### Private functions ###### */
static void rgb_led_set_pwm(const rgb_led_drv_t *dev, uint8_t r, uint8_t g, uint8_t b);
static void rgb_led_timer_callback(void *arg);

/* ###### Private variables ###### */
static const uint32_t PWM_FREQ_HZ = 5000;                 // Enough to avoid flicker.
static const uint8_t PWM_RES_BITS = 8;                    // How many brightness steps during one PWM cycle.
static const uint64_t TIMER_PERIOD_US = 10000;            // Update animation every 10ms tick.
static const uint32_t BLINK_INTERVAL_TICKS_DEFAULT = 100; // Blink interval 1s.

/* ###### Public function implementation ###### */
int rgb_led_open(rgb_led_drv_t *dev, const rgb_led_drv_config_t *cfg)
{
    if (!dev || !cfg)
    {
        return RGB_LED_DRV_ERROR;
    }

    dev->config = *cfg;
    dev->mutex = portMUX_INITIALIZER_UNLOCKED;

    dev->channel_r = 0;
    dev->channel_g = 1;
    dev->channel_b = 2;
    dev->timer_id = 0;

    /* LEDC setup */
    ledcSetup(dev->channel_r, PWM_FREQ_HZ, PWM_RES_BITS);
    ledcSetup(dev->channel_g, PWM_FREQ_HZ, PWM_RES_BITS);
    ledcSetup(dev->channel_b, PWM_FREQ_HZ, PWM_RES_BITS);

    ledcAttachPin(cfg->red_pin, dev->channel_r);
    ledcAttachPin(cfg->green_pin, dev->channel_g);
    ledcAttachPin(cfg->blue_pin, dev->channel_b);

    rgb_led_set_pwm(dev, 0, 0, 0);

    /* Animation state defaults */
    dev->blink_on = false;
    dev->blink_counter = 0;
    dev->blink_interval_ticks = BLINK_INTERVAL_TICKS_DEFAULT;
    dev->pulse_brightness = 0;
    dev->pulse_direction = 5;

    dev->pulse_color_r = 255;
    dev->pulse_color_g = 0;
    dev->pulse_color_b = 0;

    /* Timer setup */
    esp_timer_create_args_t timer_args = {
        .callback = &rgb_led_timer_callback,
        .arg = dev,
        .name = "rgb_led_timer"};

    if (esp_timer_create(&timer_args, &dev->timer_handle) != ESP_OK)
    {
        return RGB_LED_DRV_ERROR;
    }

    // TODO: Only use timer for incoming or outgoing call
    if (esp_timer_start_periodic(dev->timer_handle, TIMER_PERIOD_US) != ESP_OK)
    {
        esp_timer_delete(dev->timer_handle);
        return RGB_LED_DRV_ERROR;
    }

    return RGB_LED_DRV_OK;
}

void rgb_led_close(rgb_led_drv_t *dev)
{
    if (!dev)
    {
        return;
    }

    if (dev->timer_handle)
    {
        esp_timer_stop(dev->timer_handle);
        esp_timer_delete(dev->timer_handle);
        dev->timer_handle = nullptr;
    }

    rgb_led_set_pwm(dev, 0, 0, 0);
}

void rgb_led_loop(rgb_led_drv_t *dev)
{
    if (!dev)
    {
        return;
    }

    portENTER_CRITICAL(&dev->mutex);

    bool local_animation_enabled = dev->animation_enabled;
    bool local_blink_on = dev->blink_on;
    uint8_t local_pulse_brightness = dev->pulse_brightness;
    uint8_t color_r = dev->pulse_color_r;
    uint8_t color_g = dev->pulse_color_g;
    uint8_t color_b = dev->pulse_color_b;

    portEXIT_CRITICAL(&dev->mutex);

    if (local_animation_enabled)
    {
        if (local_blink_on)
        {
            uint8_t r = (local_pulse_brightness * color_r) / 255;
            uint8_t g = (local_pulse_brightness * color_g) / 255;
            uint8_t b = (local_pulse_brightness * color_b) / 255;
            rgb_led_set_pwm(dev, r, g, b);
        }
        else
        {
            rgb_led_set_pwm(dev, 0, 0, 0);
        }
    }
    else
    {
        // Always on: full target color
        rgb_led_set_pwm(dev, color_r, color_g, color_b);
    }
}

int rgb_led_set_blink_interval(rgb_led_drv_t *dev, uint32_t interval_ms)
{
    if (!dev)
    {
        return RGB_LED_DRV_ERROR;
    }

    portENTER_CRITICAL(&dev->mutex);

    if (interval_ms == RGB_LED_BLINK_INTERVAL_ALWAYS_ON)
    {
        dev->animation_enabled = false;
    }
    else
    {
        dev->animation_enabled = true;
        dev->blink_interval_ticks = interval_ms / 10;
        if (dev->blink_interval_ticks == 0)
            dev->blink_interval_ticks = 1;
    }

    portEXIT_CRITICAL(&dev->mutex);

    return RGB_LED_DRV_OK;
}

int rgb_led_set_color(rgb_led_drv_t *dev, uint8_t r, uint8_t g, uint8_t b)
{
    if (!dev)
    {
        return RGB_LED_DRV_ERROR;
    }

    portENTER_CRITICAL(&dev->mutex);
    dev->pulse_color_r = r;
    dev->pulse_color_g = g;
    dev->pulse_color_b = b;
    portEXIT_CRITICAL(&dev->mutex);

    return RGB_LED_DRV_OK;
}

int rgb_led_force_off(rgb_led_drv_t *dev)
{
    if (!dev)
    {
        return RGB_LED_DRV_ERROR;
    }

    portENTER_CRITICAL(&dev->mutex);
    dev->animation_enabled = false;
    dev->pulse_color_r = 0;
    dev->pulse_color_g = 0;
    dev->pulse_color_b = 0;
    portEXIT_CRITICAL(&dev->mutex);

    rgb_led_set_pwm(dev, 0, 0, 0);

    return RGB_LED_DRV_OK;
}

/* ###### Private functions implementation ###### */
static void rgb_led_set_pwm(const rgb_led_drv_t *dev, uint8_t r, uint8_t g, uint8_t b)
{
    ledcWrite(dev->channel_r, 255 - r);
    ledcWrite(dev->channel_g, 255 - g);
    ledcWrite(dev->channel_b, 255 - b);
}

static void rgb_led_timer_callback(void *arg)
{
    rgb_led_drv_t *dev = (rgb_led_drv_t *)arg;

    portENTER_CRITICAL(&dev->mutex);

    if (dev->animation_enabled)
    {
        dev->blink_counter++;
        if (dev->blink_counter >= dev->blink_interval_ticks)
        {
            dev->blink_counter = 0;
            dev->blink_on = !dev->blink_on;
        }

        dev->pulse_brightness += dev->pulse_direction;
        if (dev->pulse_brightness <= 0 || dev->pulse_brightness >= 255)
        {
            dev->pulse_direction = -dev->pulse_direction;
        }
    }

    portEXIT_CRITICAL(&dev->mutex);
}
