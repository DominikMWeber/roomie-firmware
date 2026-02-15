
/** @file rgb_ws2812_drv.h
 *
 * @brief Digital (single-wire) RGB LED driver for one WS2812 / NeoPixel using ESP-IDF led_strip (RMT backend).
 *
 * @details
 * This driver targets a single addressable WS2812 LED (a.k.a. NeoPixel). WS2812 LEDs are driven via a
 * timing-sensitive, one-wire protocol (~800 kHz). On ESP32 targets this is typically generated using the
 * RMT peripheral through ESP-IDF's led_strip component.
 *
 * The API mirrors the discrete PWM RGB driver (open/close/set_color/force_off), but the electrical interface
 * differs:
 * - 1 data GPIO (DIN) instead of 3 PWM pins
 * - Requires VCC and GND (often 5V; consider level shifting from 3.3V GPIO for reliability)
 *
 * Scope: single LED only (index 0).
 *
 * @par COPYRIGHT NOTICE: (c) 2026 Dominik Weber. All rights reserved.
 */

#ifndef __RGB_WS2812_DRV__H__
#define __RGB_WS2812_DRV__H__

#include <stdint.h>
#include <stdbool.h>
#include "base_log.h"

#ifdef __cplusplus
extern "C"
{
#endif

#define RGB_WS2812_DRV_OK 0
#define RGB_WS2812_DRV_ERROR -1

    typedef struct
    {
        int data_pin;   ///< GPIO connected to WS2812 DIN
        base_log_t log; ///< Logging interface, provided by application code

    } rgb_ws2812_drv_config_t;

    typedef struct
    {
        bool initialized;
        int data_pin;
        base_log_t log;

        void *strip; ///< Opaque led_strip_handle_t to keep this header stable across IDF versions

    } rgb_ws2812_drv_t;

    int rgb_ws2812_open(rgb_ws2812_drv_t *dev, const rgb_ws2812_drv_config_t *cfg);
    int rgb_ws2812_close(rgb_ws2812_drv_t *dev);

    int rgb_ws2812_set_color(rgb_ws2812_drv_t *dev, uint8_t r, uint8_t g, uint8_t b);
    int rgb_ws2812_force_off(rgb_ws2812_drv_t *dev);

#ifdef __cplusplus
}
#endif

#endif /* __RGB_WS2812_DRV__H__ */