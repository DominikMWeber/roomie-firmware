/* ###### Includes ###### */
#include "rgb_led_drv.h"
#include <Arduino.h>

/* ###### Private defines ###### */

/* ###### Private functions ###### */
static void rgb_led_set_pwm(const rgb_led_drv_t *dev, uint8_t r, uint8_t g, uint8_t b);
static void rgb_led_timer_callback(void *arg);

/* ###### Private variables ###### */
static const uint32_t PWM_FREQ_HZ = 5000;      // Enough to avoid flicker.
static const uint8_t PWM_RES_BITS = 8;         // How many brightness steps during one PWM cycle.
static const uint64_t TIMER_PERIOD_US = 50000; // Update animation every 50ms.
static const uint16_t PULSE_COUNT_LIMIT = 230; // Don't use maximum of 255 since it will overflow with the increment.

/* ###### Public function implementation ###### */
int rgb_led_open(rgb_led_drv_t *dev, const rgb_led_drv_config_t *cfg)
{
    if (!dev || !cfg)
    {
        return RGB_LED_DRV_ERROR;
    }

    dev->config = *cfg;
    dev->mutex = portMUX_INITIALIZER_UNLOCKED;

    dev->channel_r = 0; // TODO: + use different channels for every driver instance (right?)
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
    dev->pulse_brightness = 0;
    dev->animation_enabled = false;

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

    // TODO: ++ Only use timer for incoming or outgoing call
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

    /*
    NOTE:
    The device struct is also accessed by the timer interrupt routine, which updates the LED state variables.
    To avoid race conditions, this section is blocked by a mutex (= interrupts blocked, atomic access).
    */
    portENTER_CRITICAL(&dev->mutex);

    bool local_animation_enabled = dev->animation_enabled;
    uint16_t local_pulse_brightness = dev->pulse_brightness;
    uint8_t color_r = dev->pulse_color_r;
    uint8_t color_g = dev->pulse_color_g;
    uint8_t color_b = dev->pulse_color_b;

    portEXIT_CRITICAL(&dev->mutex);

    if (local_animation_enabled)
    {
        /*
        NOTE:
        Be aware that local_pulse_brightness and PULSE_COUNT_LIMIT may contain values outside the range of uint8_t.
        Since both values are used to scale the color between 0 and 1 the result will still fit into a uint8_t.
        */
        uint8_t r = (local_pulse_brightness * color_r) / PULSE_COUNT_LIMIT;
        uint8_t g = (local_pulse_brightness * color_g) / PULSE_COUNT_LIMIT;
        uint8_t b = (local_pulse_brightness * color_b) / PULSE_COUNT_LIMIT;
        rgb_led_set_pwm(dev, r, g, b);
    }
    else
    {
        /* Always on: full target color */
        rgb_led_set_pwm(dev, color_r, color_g, color_b);
    }
}

int rgb_led_set_pulse_interval(rgb_led_drv_t *dev, uint32_t interval_ms)
{
    if (!dev)
    {
        return RGB_LED_DRV_ERROR;
    }

    /* Aquire spinlock to avoid race conditions. See comment above. */
    portENTER_CRITICAL(&dev->mutex);

    if (interval_ms == RGB_LED_PULSE_INTERVAL_ALWAYS_ON)
    {
        dev->animation_enabled = false;
    }
    else
    {
        dev->animation_enabled = true;

        /* Calculate pulse increment based on the defined timing constants. */
        // TODO: + Check neccessary casts and use 1000.0f instead of 1000.0 (double):
        // float pulse_increment_f = ((TIMER_PERIOD_US / 1000.0f) / interval_ms) * PULSE_COUNT_LIMIT;
        float pulse_increment_f = (((float)TIMER_PERIOD_US / 1000.0) / ((float)interval_ms)) * PULSE_COUNT_LIMIT;
        dev->pulse_increment = (uint8_t)pulse_increment_f;

        Serial.println("Pulse increment:");
        Serial.println(dev->pulse_increment);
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

    /* Aquire spinlock to avoid race conditions. See comment above. */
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

    /* Aquire spinlock to avoid race conditions. See comment above. */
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

    /* Aquire spinlock to avoid race conditions. See comment above. */
    portENTER_CRITICAL(&dev->mutex);

    if (dev->animation_enabled)
    {
        dev->pulse_brightness += dev->pulse_increment;
        if (dev->pulse_brightness <= 0 || dev->pulse_brightness >= PULSE_COUNT_LIMIT)
        {
            dev->pulse_increment = -dev->pulse_increment;
            dev->pulse_brightness += dev->pulse_increment;
        }
    }

    portEXIT_CRITICAL(&dev->mutex);
}
