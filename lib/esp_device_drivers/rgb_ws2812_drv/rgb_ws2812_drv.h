
/** @file rgb_ws2812_drv.h
 *
 * @brief Digital (single-wire) RGB LED driver for one WS2812 / NeoPixel using
 * ESP-IDF legacy RMT.
 *
 * @details
 * This driver targets a single addressable WS2812 LED (a.k.a. NeoPixel). WS2812
 * LEDs are driven via a timing-sensitive, one-wire protocol (~800 kHz). To
 * generate the waveform reliably, this driver uses the ESP-IDF legacy RMT
 * driver (ESP-IDF 4.4.x, as used by Arduino-ESP32 2.x).
 *
 * The API mirrors the discrete PWM RGB driver concept (timer advances
 * animation, loop applies output), but the electrical interface differs:
 * - 1 data GPIO (DIN) instead of 3 PWM pins
 * - Requires VCC and GND (often 5V; consider level shifting from 3.3V GPIO for
 * reliability)
 *
 * Scope: single LED only (index 0).
 *
 * @par COPYRIGHT NOTICE: (c) 2026 Dominik Weber. All rights reserved.
 */

#ifndef __RGB_WS2812_DRV__H__
#define __RGB_WS2812_DRV__H__

#include "base_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

#define RGB_WS2812_DRV_OK    0
#define RGB_WS2812_DRV_ERROR -1

#define RGB_WS2812_PULSE_INTERVAL_ALWAYS_ON 0
#define RGB_WS2812_PULSE_INTERVAL_FAST      400
#define RGB_WS2812_PULSE_INTERVAL_MEDIUM    700
#define RGB_WS2812_PULSE_INTERVAL_SLOW      1000

#define RGB_WS2812_COLOR_OFF    0, 0, 0
#define RGB_WS2812_COLOR_RED    255, 0, 0
#define RGB_WS2812_COLOR_GREEN  0, 255, 0
#define RGB_WS2812_COLOR_BLUE   0, 0, 255
#define RGB_WS2812_COLOR_PURPLE 160, 0, 128
#define RGB_WS2812_COLOR_WHITE  255, 255, 255
#define RGB_WS2812_COLOR_YELLOW 255, 255, 0

    typedef struct
    {
        int        data_pin; ///< GPIO connected to WS2812 DIN
        base_log_t log; ///< Logging interface, provided by application code

    } rgb_ws2812_drv_config_t;

    typedef struct
    {
        bool initialized;
        int  data_pin;

        int rmt_channel;

        esp_timer_handle_t timer_handle;

        /* Animation state */
        bool animation_enabled;

        volatile int16_t pulse_brightness;
        volatile int16_t pulse_increment;

        /* Pulse color */
        volatile uint8_t pulse_color_r;
        volatile uint8_t pulse_color_g;
        volatile uint8_t pulse_color_b;

        /* Output update flag (set by timer / setters, consumed by loop) */
        volatile bool output_dirty;

        /* Remember last transmitted value to avoid redundant frames */
        uint8_t last_r;
        uint8_t last_g;
        uint8_t last_b;

        portMUX_TYPE mutex;
        base_log_t   log;

    } rgb_ws2812_drv_t;

    /**
     * @brief   Opens and configures the WS2812 LED driver instance (singleton).
     *
     * @note Only one instance can be active. Attempting to initialize multiple
     * instances will result in an error.
     *
     * @param[out]  dev     Driver instance struct to be initialized
     * @param[in]   cfg     Configuration struct
     *
     * @return  RGB_WS2812_DRV_OK on success, RGB_WS2812_DRV_ERROR otherwise
     */
    int rgb_ws2812_open(rgb_ws2812_drv_t*              dev,
                        const rgb_ws2812_drv_config_t* cfg);

    /**
     * @brief   Closes the WS2812 LED driver singleton instance and releases all
     * resources.
     *
     * @param[in, out]  dev Driver instance struct
     *
     * @return  RGB_WS2812_DRV_OK on success, RGB_WS2812_DRV_ERROR otherwise
     */
    int rgb_ws2812_close(rgb_ws2812_drv_t* dev);

    /**
     * @brief This function should be called periodically to execute output
     * updates.
     *
     * @details
     * The WS2812 output is only updated when the internal state has changed
     * (output_dirty). Animation state is advanced by an esp_timer callback,
     * similar to rgb_pwm_drv.
     */
    int rgb_ws2812_update(rgb_ws2812_drv_t* dev);

    /**
     * @brief   Sets the pulse interval in milliseconds.
     *
     * @param[in]  dev         Driver instance struct
     * @param[in]  interval_ms Interval in milliseconds (0 = always on)
     *
     * @return  RGB_WS2812_DRV_OK on success, RGB_WS2812_DRV_ERROR otherwise
     */
    int rgb_ws2812_set_pulse_interval(rgb_ws2812_drv_t* dev,
                                      uint32_t          interval_ms);

    /**
     * @brief   Sets the LED base color as RGB values.
     *
     * @details
     * If pulse animation is enabled, the actual output color is scaled by the
     * current pulse brightness. The new value is applied in rgb_ws2812_update()
     * (or immediately by rgb_ws2812_force_off()).
     *
     * @param[in]  dev Driver instance struct
     * @param[in]  r   Red value (0-255)
     * @param[in]  g   Green value (0-255)
     * @param[in]  b   Blue value (0-255)
     *
     * @return  RGB_WS2812_DRV_OK on success, RGB_WS2812_DRV_ERROR otherwise
     */
    int rgb_ws2812_set_color(rgb_ws2812_drv_t* dev, uint8_t r, uint8_t g,
                             uint8_t b);

    /**
     * @brief   Forces the LED to turn off immediately.
     *
     * @details
     * Disables pulse animation and transmits an OFF frame right away.
     *
     * @param[in]  dev Driver instance struct
     *
     * @return  RGB_WS2812_DRV_OK on success, RGB_WS2812_DRV_ERROR otherwise
     */
    int rgb_ws2812_force_off(rgb_ws2812_drv_t* dev);

#ifdef __cplusplus
}
#endif

#endif /* __RGB_WS2812_DRV__H__ */
