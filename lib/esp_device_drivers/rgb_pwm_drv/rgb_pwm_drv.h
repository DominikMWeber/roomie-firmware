/** @file rgb_pwm_drv.h
 *
 * @brief Discrete (3-wire) RGB LED driver using ESP-IDF LEDC PWM.
 *
 * @details
 * This driver targets non-addressable RGB LEDs that expose separate R/G/B pins.
 * It drives three GPIOs with LEDC PWM (8-bit values 0..255) and provides an
 * optional pulsing animation implemented using an esp_timer.
 *
 * Electrical assumption: common-anode / active-low LED wiring (PWM duty is
 * inverted internally so 0 = off and 255 = full brightness).
 *
 * Scope: this is NOT for digital/addressable LEDs (e.g., WS2812/SK6812/APA102).
 *
 * @par COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#ifndef __RGB_PWM_DRV__H__
#define __RGB_PWM_DRV__H__

#include <stdint.h>
#include "esp_timer.h"
#include "driver/ledc.h"
#include "freertos/FreeRTOS.h"
#include "base_log.h"

#ifdef __cplusplus
extern "C"
{
#endif

    /* ###### Global defines and switches ###### */
#define RGB_PWM_DRV_OK 0     ///< Simple HAL level error: OK!
#define RGB_PWM_DRV_ERROR -1 ///< Simple HAL level error: ERROR!

#define RGB_PWM_PULSE_INTERVAL_ALWAYS_ON 0
#define RGB_PWM_PULSE_INTERVAL_FAST 400
#define RGB_PWM_PULSE_INTERVAL_MEDIUM 700
#define RGB_PWM_PULSE_INTERVAL_SLOW 1000

#define RGB_PWM_COLOR_OFF 0, 0, 0
#define RGB_PWM_COLOR_RED 255, 0, 0
#define RGB_PWM_COLOR_GREEN 0, 255, 0
#define RGB_PWM_COLOR_BLUE 0, 0, 255
#define RGB_PWM_COLOR_PURPLE 160, 0, 128
#define RGB_PWM_COLOR_WHITE 255, 255, 255

    /* ###### Global variables and structs ###### */
    /**
     * @brief Struct for configuring the RGB led driver instance.
     */
    typedef struct
    {
        int red_pin;    ///< GPIO pin for red led.
        int green_pin;  ///< GPIO pin for green led.
        int blue_pin;   ///< GPIO pin for blue led.
        base_log_t log; ///< Logging interface, provided by application code

    } rgb_pwm_drv_config_t;

    /**
     * @brief Struct for handling the RGB led driver instance (singleton).
     *
     * @note This driver implements a singleton pattern. Only one instance can be
     *       initialized at a time. Attempting to initialize multiple instances will
     *       result in an error.
     */
    typedef struct
    {
        int channel_r;
        int channel_g;
        int channel_b;

        esp_timer_handle_t timer_handle;

        /* Animation state */
        bool animation_enabled;

        volatile int16_t pulse_brightness;
        volatile uint16_t pulse_increment;

        /* Pulse color */
        volatile uint8_t pulse_color_r;
        volatile uint8_t pulse_color_g;
        volatile uint8_t pulse_color_b;

        portMUX_TYPE mutex;

        base_log_t log;

    } rgb_pwm_drv_t;

    /* ###### Header functions ###### */
    /**
     * @brief   Opens and configures the RGB led driver instance (singleton).
     *
     * @note Only one instance can be active. Calling this function when an instance
     *       is already open will return an error.
     *
     * @param[out]  dev     Driver instance struct to be initialized
     * @param[in]   cfg     Configuration struct
     *
     * @return  RGB_PWM_DRV_OK on success, RGB_PWM_DRV_ERROR if already initialized
     */
    int rgb_pwm_open(rgb_pwm_drv_t *dev, const rgb_pwm_drv_config_t *cfg);

    /**
     * @brief   Closes the RGB led driver singleton instance and releases all resources.
     *
     * @param[in, out]  dev Driver instance struct
     *
     * @return  RGB_PWM_DRV_OK on success, RGB_PWM_DRV_ERROR if timer operations fail
     */
    int rgb_pwm_close(rgb_pwm_drv_t *dev);

    /**
     * @brief This function should be called periodically to execute the animation updates.
     *
     * @param[in, out]  dev Driver instance struct
     *
     * @return  RGB_PWM_DRV_OK on success, RGB_PWM_DRV_ERROR otherwise
     */
    int rgb_pwm_update(rgb_pwm_drv_t *dev);

    /**
     * @brief   Sets the pulse interval in milliseconds.
     *
     * @param[in]  dev         Driver instance struct
     * @param[in]  interval_ms Interval in milliseconds (0 = always on)
     *
     * @return  RGB_PWM_DRV_OK on success, RGB_PWM_DRV_ERROR otherwise
     */
    int rgb_pwm_set_pulse_interval(rgb_pwm_drv_t *dev, uint32_t interval_ms);

    /**
     * @brief   Sets the LED color as RGB values.
     *
     * @param[in]  dev Driver instance struct
     * @param[in]  r   Red value (0-255)
     * @param[in]  g   Green value (0-255)
     * @param[in]  b   Blue value (0-255)
     *
     * @return  RGB_PWM_DRV_OK on success, RGB_PWM_DRV_ERROR otherwise
     */
    int rgb_pwm_set_color(rgb_pwm_drv_t *dev, uint8_t r, uint8_t g, uint8_t b);

    /**
     * @brief   Forces the LED to turn off immediately.
     *
     * @param[in]  dev Driver instance struct
     *
     * @return  RGB_PWM_DRV_OK on success, RGB_PWM_DRV_ERROR otherwise
     */
    int rgb_pwm_force_off(rgb_pwm_drv_t *dev);

#ifdef __cplusplus
}
#endif

#endif /* __RGB_PWM_DRV__H__ */
