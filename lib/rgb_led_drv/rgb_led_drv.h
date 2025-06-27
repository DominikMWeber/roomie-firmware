/** @file rgb_led_drv.h
 *
 * @brief HAL driver for a RGB led with blink and pulse functionalities.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#ifndef __RGB_LED_DRV__H__
#define __RGB_LED_DRV__H__

#include <stdint.h>
#include "esp_timer.h"
#include "driver/ledc.h"
#include "freertos/FreeRTOS.h"

#ifdef __cplusplus
extern "C"
{
#endif

    /* ###### Global defines and switches ###### */
#define RGB_LED_DRV_OK 0     ///< Simple HAL level error: OK!
#define RGB_LED_DRV_ERROR -1 ///< Simple HAL level error: ERROR!

#define RGB_LED_BLINK_INTERVAL_ALWAYS_ON 0
#define RGB_LED_BLINK_INTERVAL_FAST 250
#define RGB_LED_BLINK_INTERVAL_MEDIUM 500
#define RGB_LED_BLINK_INTERVAL_SLOW 1000

#define RGB_LED_COLOR_OFF 0, 0, 0
#define RGB_LED_COLOR_RED 255, 0, 0
#define RGB_LED_COLOR_GREEN 0, 255, 0
#define RGB_LED_COLOR_BLUE 0, 0, 255
#define RGB_LED_COLOR_WHITE 255, 255, 255

    /* ###### Global variables and structs ###### */
    /**
     * @brief Struct for configuring the RGB led driver instance.
     */
    typedef struct
    {
        int red_pin;   ///< GPIO pin for red led.
        int green_pin; ///< GPIO pin for green led.
        int blue_pin;  ///< GPIO pin for blue led.

    } rgb_led_drv_config_t;

    /**
     * @brief Struct for handling the RGB led driver instance.
     */
    typedef struct
    {
        rgb_led_drv_config_t config;

        int channel_r;
        int channel_g;
        int channel_b;
        int timer_id;

        esp_timer_handle_t timer_handle;

        /* Animation state */
        bool animation_enabled;

        volatile bool blink_on;
        volatile uint32_t blink_counter;
        uint32_t blink_interval_ticks;

        volatile uint8_t pulse_brightness;
        volatile int8_t pulse_direction;

        /* Pulse color */
        volatile uint8_t pulse_color_r;
        volatile uint8_t pulse_color_g;
        volatile uint8_t pulse_color_b;

        portMUX_TYPE mutex;

    } rgb_led_drv_t;

    /* ###### Header functions ###### */
    /**
     * @brief   Opens and configures the RGB led driver using a timer instance.
     *          Copies relevant configuration fields to the driver instance struct.
     *
     * @param[out]  dev     Driver instance struct
     * @param[in]   config  Configuration struct
     *
     * @return  Error code (0 or -1)
     */
    int rgb_led_open(rgb_led_drv_t *dev, const rgb_led_drv_config_t *cfg);

    /**
     * @brief   Closes the RGB led driver.
     *
     * @param[in, out]  dev Driver instance struct
     *
     * @return  void
     */
    void rgb_led_close(rgb_led_drv_t *dev);

    /**
     * @brief This function should be called periodically to execeute the application code.
     *
     * @param[in, out]  dev Driver instance struct
     *
     * @return  void
     */
    void rgb_led_loop(rgb_led_drv_t *dev);

    /**
     * @brief   Sets the blink interval in ms.
     *
     * @param[in]  dev     Driver instance struct
     * @param[in]  intercal_ms  Interval in milliseconds
     *
     * @return  Error code (0 or -1)
     */
    int rgb_led_set_blink_interval(rgb_led_drv_t *dev, uint32_t interval_ms);

    /**
     * @brief   Sets the led color as RGB values.
     *
     * @param[in]  dev     Driver instance struct
     * @param[in]  r  red value
     * @param[in]  g  red value
     * @param[in]  b  blue value
     *
     * @return  Error code (0 or -1)
     */
    int rgb_led_set_color(rgb_led_drv_t *dev, uint8_t r, uint8_t g, uint8_t b);

    /**
     * @brief   Forces the LED to turn off immediately.
     *
     * @param[in]  dev     Driver instance struct
     *
     * @return  Error code (0 or -1)
     */
    int rgb_led_force_off(rgb_led_drv_t *dev);

#ifdef __cplusplus
}
#endif

#endif /* __RGB_LED_DRV__H__ */
