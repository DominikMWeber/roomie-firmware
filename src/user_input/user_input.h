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
#define USER_INPUT_OK 0
#define USER_INPUT_ERROR -1

    /* ###### Global variables and structs ###### */
    /* ###### Header functions ###### */

    /**
     * @brief   Initialize user input module with button configurations.
     *
     * Sets up button drivers with the provided configurations.
     * Must be called before using other user_input functions.
     *
     * @param[in] green_cfg  Configuration for green button
     * @param[in] red_cfg    Configuration for red button
     *
     * @return  USER_INPUT_OK on success, USER_INPUT_ERROR on failure
     */
    int user_input_init(const btn_drv_config_t *green_cfg, const btn_drv_config_t *red_cfg);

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

#ifdef __cplusplus
}
#endif

#endif // __USER_INPUT_H__
