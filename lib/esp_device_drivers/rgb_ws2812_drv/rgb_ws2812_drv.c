/** @file rgb_ws2812_drv.c
 *
 * @brief Digital (single-wire) RGB LED driver for one WS2812 / NeoPixel using
 * ESP-IDF RMT.
 *
 * @details
 * This driver targets a single addressable WS2812 LED (a.k.a. NeoPixel). The
 * WS2812 is driven via a timing-sensitive, one-wire protocol (~800 kHz). To
 * generate the waveform reliably, this driver uses the ESP-IDF legacy RMT
 * driver (ESP-IDF 4.4.x, as used by Arduino-ESP32 2.x).
 *
 * Animation concept mirrors rgb_pwm_drv:
 * - An esp_timer callback advances animation state every 50 ms.
 * - rgb_ws2812_update() applies the current state to the LED.
 * - Output is only transmitted when state changed (output_dirty / value
 * changed).
 *
 * @par COPYRIGHT NOTICE: (c) 2026 Dominik Weber. All rights reserved.
 */

/* ###### Includes ###### */
#include "rgb_ws2812_drv.h"

#include <stddef.h>

#include "driver/rmt.h"
#include "esp_rom_sys.h" // esp_rom_delay_us

/* ###### Private defines ###### */

/*
 * WS2812 timing (typical):
 * - 0 = T0H ~ 0.4 us + T0L ~ 0.85 us
 * - 1 = T1H ~ 0.8 us + T1L ~ 0.45 us
 * Bit period ~ 1.25 us
 * Reset time > 50 us low
 */
static const uint8_t  RMT_CLK_DIV = 8; // 80 MHz / 8 = 10 MHz => 0.1 us per tick
static const uint16_t WS_T0H_TICKS = 4;  // 0.4 us
static const uint16_t WS_T0L_TICKS = 9;  // 0.9 us
static const uint16_t WS_T1H_TICKS = 8;  // 0.8 us
static const uint16_t WS_T1L_TICKS = 5;  // 0.5 us
static const uint16_t WS_RESET_US  = 60; // > 50 us

static const uint64_t TIMER_PERIOD_US = 50000; // Update animation every 50ms.
static const uint16_t PULSE_COUNT_LIMIT =
    230; // Don't use maximum of 255 since it will overflow with the increment.

/* ###### Private functions ###### */
static int  rgb_ws2812_send_grb(rgb_ws2812_drv_t* dev, uint8_t r, uint8_t g,
                                uint8_t b);
static void rgb_ws2812_timer_callback(void* arg);

/* ###### Private variables ###### */
static rgb_ws2812_drv_t* g_rgb_ws2812_instance = NULL;

/* ###### Public function implementation ###### */
int rgb_ws2812_open(rgb_ws2812_drv_t* dev, const rgb_ws2812_drv_config_t* cfg)
{
    if (dev == NULL || cfg == NULL)
    {
        return RGB_WS2812_DRV_ERROR;
    }

    /* Check if already initialized (singleton pattern) */
    if (g_rgb_ws2812_instance != NULL)
    {
        BASE_LOG(cfg->log, BASE_LOG_ERROR, "WS2812 driver already initialized");
        return RGB_WS2812_DRV_ERROR;
    }

    /* Initialize spinlock */
    dev->mutex = (portMUX_TYPE)portMUX_INITIALIZER_UNLOCKED;

    dev->initialized = false;
    dev->data_pin    = cfg->data_pin;
    dev->log         = cfg->log;

    /* Fixed channel assignment like in rgb_pwm_drv */
    dev->rmt_channel = RMT_CHANNEL_0;

    /* RMT setup */
    rmt_config_t rmt_cfg =
        RMT_DEFAULT_CONFIG_TX(cfg->data_pin, (rmt_channel_t)dev->rmt_channel);
    rmt_cfg.clk_div                  = RMT_CLK_DIV;
    rmt_cfg.tx_config.loop_en        = false;
    rmt_cfg.tx_config.carrier_en     = false;
    rmt_cfg.tx_config.idle_output_en = true;
    rmt_cfg.tx_config.idle_level     = RMT_IDLE_LEVEL_LOW;

    if (rmt_config(&rmt_cfg) != ESP_OK)
    {
        BASE_LOG(cfg->log, BASE_LOG_ERROR,
                 "Failed configuring RMT (GPIO=%d, channel=%d)", cfg->data_pin,
                 dev->rmt_channel);
        return RGB_WS2812_DRV_ERROR;
    }

    if (rmt_driver_install((rmt_channel_t)dev->rmt_channel, 0, 0) != ESP_OK)
    {
        BASE_LOG(cfg->log, BASE_LOG_ERROR,
                 "Failed installing RMT driver (channel=%d)", dev->rmt_channel);
        return RGB_WS2812_DRV_ERROR;
    }

    /* Animation state defaults */
    dev->pulse_brightness  = 0;
    dev->pulse_increment   = 0;
    dev->animation_enabled = false;

    dev->pulse_color_r = 0;
    dev->pulse_color_g = 0;
    dev->pulse_color_b = 0;

    dev->output_dirty = true;
    dev->last_r       = 0;
    dev->last_g       = 0;
    dev->last_b       = 0;

    /* Timer setup */
    esp_timer_create_args_t timer_args = {.callback =
                                              &rgb_ws2812_timer_callback,
                                          .arg  = dev,
                                          .name = "rgb_ws2812_timer"};

    if (esp_timer_create(&timer_args, &dev->timer_handle) != ESP_OK)
    {
        rmt_driver_uninstall((rmt_channel_t)dev->rmt_channel);

        BASE_LOG(cfg->log, BASE_LOG_ERROR,
                 "Failed creating timer instance (period=%llu us)",
                 TIMER_PERIOD_US);

        return RGB_WS2812_DRV_ERROR;
    }

    if (esp_timer_start_periodic(dev->timer_handle, TIMER_PERIOD_US) != ESP_OK)
    {
        esp_timer_delete(dev->timer_handle);
        dev->timer_handle = NULL;
        rmt_driver_uninstall((rmt_channel_t)dev->rmt_channel);

        BASE_LOG(cfg->log, BASE_LOG_ERROR,
                 "Failed starting periodic timer (period=%llu us)",
                 TIMER_PERIOD_US);

        return RGB_WS2812_DRV_ERROR;
    }

    dev->initialized      = true;
    g_rgb_ws2812_instance = dev;

    /* Start OFF */
    if (rgb_ws2812_send_grb(dev, 0, 0, 0) != RGB_WS2812_DRV_OK)
    {
        (void)rgb_ws2812_close(dev);
        return RGB_WS2812_DRV_ERROR;
    }

    BASE_LOG(cfg->log, BASE_LOG_INFO,
             "open: DIN=%d (RMT channel=%d, clk_div=%u)", cfg->data_pin,
             dev->rmt_channel, RMT_CLK_DIV);

    return RGB_WS2812_DRV_OK;
}

int rgb_ws2812_close(rgb_ws2812_drv_t* dev)
{
    if (dev == NULL)
    {
        return RGB_WS2812_DRV_ERROR;
    }

    if (dev->initialized == false)
    {
        return RGB_WS2812_DRV_ERROR;
    }

    /* Stop and delete the timer */
    if (dev->timer_handle != NULL)
    {
        if (esp_timer_stop(dev->timer_handle) != ESP_OK)
        {
            BASE_LOG(dev->log, BASE_LOG_ERROR,
                     "close: Failed stopping timer instance");
            return RGB_WS2812_DRV_ERROR;
        }

        if (esp_timer_delete(dev->timer_handle) != ESP_OK)
        {
            BASE_LOG(dev->log, BASE_LOG_ERROR,
                     "close: Failed deleting timer instance");
            return RGB_WS2812_DRV_ERROR;
        }

        dev->timer_handle = NULL;
    }

    /* Turn off LED */
    if (rgb_ws2812_send_grb(dev, 0, 0, 0) != RGB_WS2812_DRV_OK)
    {
        BASE_LOG(dev->log, BASE_LOG_ERROR, "close: Failed turning off LED");
        /* Continue with uninstall to avoid leaks */
    }

    (void)rmt_driver_uninstall((rmt_channel_t)dev->rmt_channel);

    dev->initialized      = false;
    g_rgb_ws2812_instance = NULL;

    BASE_LOG(dev->log, BASE_LOG_INFO, "close: WS2812 driver closed");

    return RGB_WS2812_DRV_OK;
}

int rgb_ws2812_update(rgb_ws2812_drv_t* dev)
{
    if (dev == NULL)
    {
        return RGB_WS2812_DRV_ERROR;
    }

    if (dev->initialized == false)
    {
        return RGB_WS2812_DRV_ERROR;
    }

    /*
    NOTE:
    The device struct is also accessed by the timer callback routine, which
    updates the LED state variables. To avoid race conditions, this section is
    blocked by a mutex (= interrupts blocked, atomic access).
    */
    portENTER_CRITICAL(&dev->mutex);

    bool     local_animation_enabled = dev->animation_enabled;
    uint16_t local_pulse_brightness  = dev->pulse_brightness;
    uint8_t  color_r                 = dev->pulse_color_r;
    uint8_t  color_g                 = dev->pulse_color_g;
    uint8_t  color_b                 = dev->pulse_color_b;
    bool     local_dirty             = dev->output_dirty;
    dev->output_dirty                = false;

    portEXIT_CRITICAL(&dev->mutex);

    if (local_dirty == false)
    {
        return RGB_WS2812_DRV_OK;
    }

    uint8_t r = color_r;
    uint8_t g = color_g;
    uint8_t b = color_b;

    if (local_animation_enabled == true)
    {
        /* Scale target color by pulse brightness */
        r = (local_pulse_brightness * color_r) / PULSE_COUNT_LIMIT;
        g = (local_pulse_brightness * color_g) / PULSE_COUNT_LIMIT;
        b = (local_pulse_brightness * color_b) / PULSE_COUNT_LIMIT;
    }

    /* Avoid redundant transmissions */
    if (r == dev->last_r && g == dev->last_g && b == dev->last_b)
    {
        return RGB_WS2812_DRV_OK;
    }

    int ret = rgb_ws2812_send_grb(dev, r, g, b);

    if (ret == RGB_WS2812_DRV_OK)
    {
        dev->last_r = r;
        dev->last_g = g;
        dev->last_b = b;
    }

    return ret;
}

int rgb_ws2812_set_pulse_interval(rgb_ws2812_drv_t* dev, uint32_t interval_ms)
{
    if (dev == NULL)
    {
        return RGB_WS2812_DRV_ERROR;
    }

    /* Aquire spinlock to avoid race conditions. */
    portENTER_CRITICAL(&dev->mutex);

    if (interval_ms == RGB_WS2812_PULSE_INTERVAL_ALWAYS_ON)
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

    dev->output_dirty = true;

    portEXIT_CRITICAL(&dev->mutex);

    return RGB_WS2812_DRV_OK;
}

int rgb_ws2812_set_color(rgb_ws2812_drv_t* dev, uint8_t r, uint8_t g, uint8_t b)
{
    if (dev == NULL)
    {
        return RGB_WS2812_DRV_ERROR;
    }

    /* Aquire spinlock to avoid race conditions. */
    portENTER_CRITICAL(&dev->mutex);
    dev->pulse_color_r = r;
    dev->pulse_color_g = g;
    dev->pulse_color_b = b;
    dev->output_dirty  = true;
    portEXIT_CRITICAL(&dev->mutex);

    return RGB_WS2812_DRV_OK;
}

int rgb_ws2812_force_off(rgb_ws2812_drv_t* dev)
{
    if (dev == NULL)
    {
        return RGB_WS2812_DRV_ERROR;
    }

    /* Aquire spinlock to avoid race conditions. */
    portENTER_CRITICAL(&dev->mutex);
    dev->animation_enabled = false;
    dev->pulse_color_r     = 0;
    dev->pulse_color_g     = 0;
    dev->pulse_color_b     = 0;
    dev->output_dirty      = true;
    portEXIT_CRITICAL(&dev->mutex);

    /* Apply immediately */
    if (rgb_ws2812_send_grb(dev, 0, 0, 0) != RGB_WS2812_DRV_OK)
    {
        return RGB_WS2812_DRV_ERROR;
    }

    dev->last_r = 0;
    dev->last_g = 0;
    dev->last_b = 0;

    return RGB_WS2812_DRV_OK;
}

/* ###### Private functions implementation ###### */
static int rgb_ws2812_send_grb(rgb_ws2812_drv_t* dev, uint8_t r, uint8_t g,
                               uint8_t b)
{
    if (dev == NULL)
    {
        return RGB_WS2812_DRV_ERROR;
    }

    /* WS2812 expects GRB order on the wire */
    uint8_t grb[3] = {g, r, b};

    rmt_item32_t items[24]; // keeps all 24 bits of the GRB values
    int          item_idx = 0;

    /* Convert bytes to bits. */
    for (int byte_idx = 0; byte_idx < 3; byte_idx++)
    {
        uint8_t val = grb[byte_idx];

        /* Fill bit items from byte values. */
        for (int bit = 7; bit >= 0; bit--)
        {
            bool bit_is_one = (val >> bit) & 0x01;

            if (bit_is_one == true) // bit is 1
            {
                items[item_idx].level0    = 1; // frame starts with 1
                items[item_idx].duration0 = WS_T1H_TICKS;
                items[item_idx].level1    = 0; // second comes 0
                items[item_idx].duration1 = WS_T1L_TICKS;
            }
            else // bit is 0
            {
                items[item_idx].level0    = 1; // frame starts with 1
                items[item_idx].duration0 = WS_T0H_TICKS;
                items[item_idx].level1    = 0; // second comes 0
                items[item_idx].duration1 = WS_T0L_TICKS;
            }

            item_idx++;
        }
    }

    if (rmt_write_items((rmt_channel_t)dev->rmt_channel, items, item_idx,
                        true) != ESP_OK)
    {
        return RGB_WS2812_DRV_ERROR;
    }

    if (rmt_wait_tx_done((rmt_channel_t)dev->rmt_channel, pdMS_TO_TICKS(10)) !=
        ESP_OK)
    {
        return RGB_WS2812_DRV_ERROR;
    }

    /* Ensure reset time */
    esp_rom_delay_us(WS_RESET_US);

    return RGB_WS2812_DRV_OK;
}

static void rgb_ws2812_timer_callback(void* arg)
{
    rgb_ws2812_drv_t* dev = (rgb_ws2812_drv_t*)arg;

    /* Aquire spinlock to avoid race conditions. */
    portENTER_CRITICAL(&dev->mutex);

    if (dev->animation_enabled == true)
    {
        dev->pulse_brightness += dev->pulse_increment;

        if (dev->pulse_brightness <= 0 ||
            dev->pulse_brightness >= PULSE_COUNT_LIMIT)
        {
            dev->pulse_increment = -dev->pulse_increment;
            dev->pulse_brightness += dev->pulse_increment;
        }

        dev->output_dirty = true;
    }

    portEXIT_CRITICAL(&dev->mutex);
}
