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

#include "btn_drv/btn_drv.h"
#include <stdbool.h>

#ifdef __cplusplus
extern "C"
{
#endif

/* ###### Global defines and switches ###### */
#define USER_INPUT_FACTORY_RESET_HOLD_TIME_MS 5000
#define USER_INPUT_NOTIFY_HOLD_TIME_MS        600

#define USER_INPUT_OK    0
#define USER_INPUT_ERROR -1

    /* ###### Global variables and structs ###### */

    /**
     * @brief Callbacks for the user input module.
     *        The callback functions will be provided by FSM code.
     */
    typedef struct
    {
        void (*on_positive_pressed)(void);  ///< Callback green button press
        void (*on_positive_released)(bool); ///< Callback green button release
        void (*on_positive_long)(void); ///< Callback long green button press
        void (*on_negative)(void);      ///< Callback red button release
        void (*on_negative_long)(void); ///< Callback long red button press

    } user_input_callbacks_t;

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
    void user_input_loop_update();

    /**
     * @brief Register callback functions for user input events. Call this once
     * during system initialization.
     *
     * @param[in]   cb  Pointer to callback struct containing all user input
     * event handlers
     * @return  void
     */
    void user_input_register_callbacks(const user_input_callbacks_t* cb);

#ifdef __cplusplus
}
#endif

#endif // __USER_INPUT_H__
