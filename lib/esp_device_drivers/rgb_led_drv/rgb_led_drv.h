/** @file rgb_led_drv.h
 *
 * @brief RGB LED HAL driver with PWM control and animation (singleton pattern).
 *
 * @par COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#ifndef __RGB_LED_DRV__H__
#define __RGB_LED_DRV__H__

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
#define RGB_LED_DRV_OK 0     ///< Simple HAL level error: OK!
#define RGB_LED_DRV_ERROR -1 ///< Simple HAL level error: ERROR!

#define RGB_LED_PULSE_INTERVAL_ALWAYS_ON 0
#define RGB_LED_PULSE_INTERVAL_FAST 400
#define RGB_LED_PULSE_INTERVAL_MEDIUM 700
#define RGB_LED_PULSE_INTERVAL_SLOW 1000

#define RGB_LED_COLOR_OFF 0, 0, 0
#define RGB_LED_COLOR_RED 255, 0, 0
#define RGB_LED_COLOR_GREEN 0, 255, 0
#define RGB_LED_COLOR_BLUE 0, 0, 255
#define RGB_LED_COLOR_PURPLE 160, 0, 128
#define RGB_LED_COLOR_WHITE 255, 255, 255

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

    } rgb_led_drv_config_t;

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

    } rgb_led_drv_t;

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
     * @return  RGB_LED_DRV_OK on success, RGB_LED_DRV_ERROR if already initialized
     */
    int rgb_led_open(rgb_led_drv_t *dev, const rgb_led_drv_config_t *cfg);

    /**
     * @brief   Closes the RGB led driver singleton instance and releases all resources.
     *
     * @param[in, out]  dev Driver instance struct
     *
     * @return  RGB_LED_DRV_OK on success, RGB_LED_DRV_ERROR if timer operations fail
     */
    int rgb_led_close(rgb_led_drv_t *dev);

    /**
     * @brief This function should be called periodically to execute the animation updates.
     *
     * @param[in, out]  dev Driver instance struct
     *
     * @return  RGB_LED_DRV_OK on success, RGB_LED_DRV_ERROR otherwise
     */
    int rgb_led_loop(rgb_led_drv_t *dev);

    /**
     * @brief   Sets the pulse interval in milliseconds.
     *
     * @param[in]  dev         Driver instance struct
     * @param[in]  interval_ms Interval in milliseconds (0 = always on)
     *
     * @return  RGB_LED_DRV_OK on success, RGB_LED_DRV_ERROR otherwise
     */
    int rgb_led_set_pulse_interval(rgb_led_drv_t *dev, uint32_t interval_ms);

    /**
     * @brief   Sets the LED color as RGB values.
     *
     * @param[in]  dev Driver instance struct
     * @param[in]  r   Red value (0-255)
     * @param[in]  g   Green value (0-255)
     * @param[in]  b   Blue value (0-255)
     *
     * @return  RGB_LED_DRV_OK on success, RGB_LED_DRV_ERROR otherwise
     */
    int rgb_led_set_color(rgb_led_drv_t *dev, uint8_t r, uint8_t g, uint8_t b);

    /**
     * @brief   Forces the LED to turn off immediately.
     *
     * @param[in]  dev Driver instance struct
     *
     * @return  RGB_LED_DRV_OK on success, RGB_LED_DRV_ERROR otherwise
     */
    int rgb_led_force_off(rgb_led_drv_t *dev);

#ifdef __cplusplus
}
#endif

#endif /* __RGB_LED_DRV__H__ */
