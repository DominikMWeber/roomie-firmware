/** @file user_input.h
 *
 * @brief User input handling module for button events and factory reset.
 *
 * Manages button debouncing, edge detection, hold detection, and dispatching
 * events to the FSM. Handles application-specific button logic including
 * factory reset via long button press.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */
#ifndef __USER_INPUT_H__
#define __USER_INPUT_H__

#include "btn_drv.h"

#ifdef __cplusplus
extern "C"
{
#endif

/* ###### Global defines and switches ###### */
#define FACTORY_RESET_HOLD_TIME_MS 5000

#define USER_INPUT_OK 0
#define USER_INPUT_ERROR -1

    /* ###### Global variables and structs ###### */

    /**
     * @brief Callback type for user green button event (pressed).
     *
     * Called when user presses green button.
     */
    typedef void (*user_input_on_positive_pressed_cb_t)(void);

    /**
     * @brief Callback type for user green button event (released).
     *
     * Called when user releases green button.
     */
    typedef void (*user_input_on_positive_released_cb_t)(void);

    /**
     * @brief Callback type for user red button event.
     *
     * Called when user releases red button.
     */
    typedef void (*user_input_on_negative_cb_t)(void);

    /**
     * @brief Callback type for long user red button event.
     *
     * Called when user presses red button for a long time.
     */
    typedef void (*user_input_on_negative_long_cb_t)(void);

    /* ###### Header functions ###### */

    /**
     * @brief   Initialize user input module with button configurations.
     *
     * Sets up button drivers with the provided configurations.
     * Must be called before using other user_input functions.
     *
     * @return  USER_INPUT_OK on success, USER_INPUT_ERROR on failure
     */
    int user_input_init();

    /**
     * @brief   Update user input processing (debouncing, event handling).
     *
     * Must be called periodically from the main loop to:
     * - Update button debouncing
     * - Detect button events (press, release, hold)
     * - Dispatch FSM events
     * - Handle factory reset trigger (5s red button hold in READY state)
     *
     * @return  void
     */
    void user_input_update();

    /**
     * @brief   Register callback for positive user input (green button press).
     *
     * The callback will be invoked when the user presses the green button. Pass NULL to unregister the callback.
     *
     * @param   cb  Callback function to invoke, or NULL to unregister
     * @return  void
     */
    void user_input_register_on_positive_pressed(user_input_on_positive_pressed_cb_t cb);

    /**
     * @brief   Register callback for positive user input (green button release).
     *
     * The callback will be invoked when the user releases the green button. Pass NULL to unregister the callback.
     *
     * @param   cb  Callback function to invoke, or NULL to unregister
     * @return  void
     */
    void user_input_register_on_positive_released(user_input_on_positive_released_cb_t cb);

    /**
     * @brief   Register callback for negative user input (red button release).
     *
     * The callback will be invoked when the user releases the red button. Pass NULL to unregister the callback.
     *
     * @param   cb  Callback function to invoke, or NULL to unregister
     * @return  void
     */
    void user_input_register_on_negative(user_input_on_negative_cb_t cb);

    /**
     * @brief   Register callback for long negative user input (red button press).
     *
     * The callback will be invoked when the user presses the red button for a longer time. Pass NULL to unregister the callback.
     *
     * @param   cb  Callback function to invoke, or NULL to unregister
     * @return  void
     */
    void user_input_register_on_negative_long(user_input_on_negative_long_cb_t cb);

#ifdef __cplusplus
}
#endif

#endif // __USER_INPUT_H__
