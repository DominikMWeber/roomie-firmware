/** @file btn_drv.h
 *
 * @brief HAL driver for button inputs with shift register debouncing.
 *
 * Features:
 * - Thread-safe with mutex protection
 * - Edge detection (pressed/released)
 * - Active-low/high support
 * - Multiple button instances
 * - Timer-based debouncing (Jack Ganssle method)
 *
 * @note Excludes ESP32 strapping pins (0, 2, 5, 12, 15)
 * @note Call btn_drv_update_debounce() periodically from main loop
 *
 * @par COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#ifndef __BTN_DRV__H__
#define __BTN_DRV__H__

#ifdef __cplusplus
extern "C"
{
#endif

#include <stdbool.h>
#include <stdint.h>
#include "base_log.h"

    /* ###### Global defines and switches ###### */
#define BTN_DRV_OK 0
#define BTN_DRV_ERROR -1

#define BTN_DRV_INPUT_PULLUP 0
#define BTN_DRV_INPUT_PULLDOWN 1

#define BTN_DRV_DEBOUNCE_TIME_MS 50 // NOTE: Must be multiples of 10 and at max 150 ms.

    /* GPIO pin limits for ESP32 */
#define BTN_DRV_GPIO_MIN 0
#define BTN_DRV_GPIO_MAX 39

    /* Button state transition helper macros (better use instance-level helpers for edge detection, see below)*/
#define BTN_DRV_PRESSED(current, previous) ((current) && !(previous))
#define BTN_DRV_RELEASED(current, previous) (!(current) && (previous))

    /* ###### Global variables and structs ###### */
    /**
     * @brief Struct for configuring the button driver instance.
     */
    typedef struct
    {
        int gpio_pin;      ///< GPIO pin number
        bool active_low;   ///< True, if button pulls to GND
        uint8_t pull_mode; ///< Use BTN_DRV_INPUT_PULLUP or BTN_DRV_INPUT_PULLDOWN
        base_log_t log;    ///< Logging interface, provided by application code

    } btn_drv_config_t;

    /**
     * @brief Struct for handling the button driver instance.
     */
    typedef struct
    {
        int gpio_pin;                     ///< GPIO pin number
        bool active_low;                  ///< Button active state logic
        uint16_t debounce_state_pressed;  ///< Debounce shift register for button press
        uint16_t debounce_state_released; ///< Debounce shift register for button release
        bool current_state;               ///< Current debounced button state
        bool previous_state;              ///< Previous debounced state (for edge detection)
        bool is_initialized;              ///< Initialization flag
        base_log_t log;                   ///< Logging interface

    } btn_drv_t;

    /**
     * @brief Struct for providing edge detection.
     */
    typedef struct
    {
        bool pressed_edge;
        bool released_edge;

    } btn_drv_edge_t;

    /* ###### Header functions ###### */

    /**
     * @brief   Opens and configures the button driver.
     *          Copies relevant configuration fields to the driver instance struct.
     *          Thread-safe operation with mutex protection.
     *
     *          NOTE: The first initialization of a button driver also initializes and launches a timer instance for debouncing.
     *
     * @param[out]  dev  Driver instance struct
     * @param[in]   cfg  Configuration struct (gpio_pin must be valid ESP32 GPIO)
     *
     * @return  BTN_DRV_OK (0) on success, BTN_DRV_ERROR (-1) on failure
     */
    int btn_drv_open(btn_drv_t *dev, const btn_drv_config_t *cfg);

    /**
     * @brief   Closes the button driver.
     *          Thread-safe operation with mutex protection.
     *
     *          NOTE: The last closing of a button driver also deinitializes and stops the timer instance for debouncing.
     *
     * @param[in]  dev Driver instance struct
     *
     * @return  BTN_DRV_OK (0) on success, BTN_DRV_ERROR (-1) on failure
     */
    int btn_drv_close(btn_drv_t *dev);

    /**
     * @brief   Reads the current debounced button state.
     *
     * @param[in]  dev Driver instance struct
     *
     * @return  true if button is pressed, false otherwise
     */
    bool btn_drv_is_pressed(const btn_drv_t *dev);

    /**
     * @brief   Checks for pressed and released edges for a button instance.
     *          Updates previous_state only once per call.
     *
     * @param[in,out] dev Button driver instance
     * @return btn_drv_edge_t struct with pressed_edge and released_edge flags
     */
    btn_drv_edge_t btn_drv_get_edges(btn_drv_t *dev);

    /**
     * @brief   Updates debounce state for all button instances.
     *          Should be called periodically from main loop (not from ISR context).
     *          Thread-safe operation with mutex protection.
     *
     *          NOTE: Uses deferred processing - actual debouncing triggered by timer callback.
     */
    void btn_drv_update_debounce(void);

#ifdef __cplusplus
}
#endif

#endif /* __BTN_DRV__H__ */
