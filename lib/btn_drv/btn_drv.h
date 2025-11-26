/** @file btn_drv.h
 *
 * @brief HAL driver for button inputs with GPIO interface and debouncing logic.
 * This module uses a timer interrupt for debouncing, since debouncing relies on time to filter out the bounces.
 *
 * "Never connect an undebounced switch to an interrupt pin." - Jack Ganssle
 * URL: https://www.ganssle.com/debouncing-pt2.htm (accessed 2025-07-08)
 *
 * @par Usage Example:
 * @code
 * #include "btn_drv.h"
 *
 * btn_drv_t my_button;
 *
 * void setup(void) {
 *     btn_drv_config_t cfg = {
 *         .gpio_pin = 4,
 *         .active_low = true,
 *         .pull_mode = BTN_DRV_INPUT_PULLUP
 *     };
 *     btn_drv_open(&my_button, &cfg);
 * }
 *
 * void loop(void) {
 *     btn_drv_update_debounce();  // Call periodically
 *
 *     if (btn_drv_is_pressed(&my_button)) {
 *         // Button pressed - do something
 *     }
 * }
 * @endcode
 *
 * @par GPIO Pin Restrictions:
 * - Valid GPIO pins: 1, 3, 4, 6-11, 13-14, 16-39
 * - Excluded pins: 0, 2, 5, 12, 15 (strapping pins)
 * - Input-only pins 34-39 are supported for buttons
 *
 * @par Thread Safety:
 * All functions are thread-safe with internal mutex protection.
 * btn_drv_update_debounce() should be called from main loop, not ISR context.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#ifndef __BTN_DRV__H__
#define __BTN_DRV__H__

#ifdef __cplusplus
extern "C"
{
#endif

#include <stdbool.h>
#include <stdint.h>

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
    } btn_drv_t;

    /*
     * NOTE: Concurrency / ownership:
     * - Each `btn_drv_t` instance is intended to be owned and actively accessed
     *   by a single task (the task that calls `btn_drv_update_debounce()` and
     *   performs edge checks). This avoids data races on the instance fields
     *   (`current_state`, `previous_state`, etc.).
     * - If two or more tasks must access the same `btn_drv_t` concurrently,
     *   the caller must provide synchronization (for example by taking the
     *   driver's `btn_mutex`, using a per-instance mutex, or consuming events
     *   from a queue). Failing to synchronize concurrent access can lead to
     *   missed edges, stale reads, or other race conditions on SMP systems.
     */

    /**
     * @brief Instance-level helpers for edge detection.
     */
    static inline bool BTN_DRV_PRESSED_DEV(btn_drv_t *dev)
    {
        if (dev == 0 || !dev->is_initialized)
            return false;
        bool cur = dev->current_state;
        bool prev = dev->previous_state;
        dev->previous_state = cur;
        return (cur && !prev);
    }

    static inline bool BTN_DRV_RELEASED_DEV(btn_drv_t *dev)
    {
        if (dev == 0 || !dev->is_initialized)
            return false;
        bool cur = dev->current_state;
        bool prev = dev->previous_state;
        dev->previous_state = cur;
        return (!cur && prev);
    }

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
