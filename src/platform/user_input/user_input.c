/** @file user_input.cpp
 *
 * @brief Implementation of user input handling module.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */
#include "user_input.h"
#include <esp_timer.h>
#include <stdint.h>

#define APP_LOG_TAG "platform.user.input"
#include "logging/app_base_log.h"
#include "logging/app_log.h"
#include "peripheral_config.h"

/* ###### Private defines ###### */

/* ###### Private variables ###### */

/* Button driver instances. */
static btn_drv_t              green_button;
static const btn_drv_config_t green_cfg = {
    .gpio_pin   = BTN_GREEN_PIN,
    .active_low = true,
    .pull_mode  = BTN_DRV_INPUT_PULLUP,
    .log =
        {
            .fn    = app_base_log,
            .tag   = "drv.btn.green",
            .level = BASE_LOG_INFO,
        },
};

static btn_drv_t              red_button;
static const btn_drv_config_t red_cfg = {
    .gpio_pin   = BTN_RED_PIN,
    .active_low = true,
    .pull_mode  = BTN_DRV_INPUT_PULLUP,
    .log =
        {
            .fn    = app_base_log,
            .tag   = "drv.btn.red",
            .level = BASE_LOG_INFO,
        },
};

/* Variables for factory reset logic. */
static uint64_t red_button_press_start =
    0; // Button must be pressed for FACTORY_RESET_HOLD_TIME_MS milliseconds to
       // trigger factory reset.
static bool factory_reset_triggered = false;

/* Registered callbacks. */
static const user_input_callbacks_t* callbacks = NULL;

/* ###### Private functions ###### */

/* ###### Public functions ###### */
int user_input_init()
{
    /* Initialize button drivers */
    if (btn_drv_open(&green_button, &green_cfg) != BTN_DRV_OK)
    {
        APP_LOGE("Failed to open button driver for: green button.");
        return USER_INPUT_ERROR;
    }

    if (btn_drv_open(&red_button, &red_cfg) != BTN_DRV_OK)
    {
        APP_LOGE("Failed to open button driver for: red button.");
        return USER_INPUT_ERROR;
    }

    red_button_press_start  = 0;
    factory_reset_triggered = false;

    APP_LOGI("Hardware for user input initialized.");
    return USER_INPUT_OK;
}

void user_input_loop_update()
{
    /* Update button debouncing. */
    btn_drv_update_debounce();

    /* Read button edges. */
    btn_drv_edge_t green_edges = btn_drv_get_edges(&green_button);
    btn_drv_edge_t red_edges   = btn_drv_get_edges(&red_button);

    /* Green Button Logic. */
    if (green_edges.pressed_edge == true)
    {
        /* FSM fires relevant events for green button press. See FSM code. */
        if (callbacks != NULL && callbacks->on_positive_pressed != NULL)
        {
            callbacks->on_positive_pressed();
        }
    }

    if (green_edges.released_edge == true)
    {
        /* FSM fires relevant events for green button press. See FSM code. */
        if (callbacks != NULL && callbacks->on_positive_released != NULL)
        {
            callbacks->on_positive_released();
        }
    }

    // TODO: Modify green button logic for notify state

    /* Red Button Logic. */
    if (red_edges.pressed_edge == true)
    {
        /* Start tracking hold time for factory reset. */
        red_button_press_start =
            esp_timer_get_time() / 1000ULL; // convert µs to ms
        factory_reset_triggered = false;
    }

    if (red_edges.released_edge == true)
    {
        /* FSM fires relevant events for red button press. See FSM code. */
        if (callbacks != NULL && callbacks->on_negative != NULL)
        {
            callbacks->on_negative();
        }

        /* Reset hold tracking for factory reset. */
        red_button_press_start  = 0;
        factory_reset_triggered = false;
    }

    /* Check for long red button press (will be used for factory reset) */
    if (red_button_press_start > 0 && factory_reset_triggered == false)
    {
        uint64_t hold_duration =
            (esp_timer_get_time() / 1000ULL) - red_button_press_start;

        if (hold_duration >= FACTORY_RESET_HOLD_TIME_MS)
        {
            factory_reset_triggered = true;

            if (callbacks != NULL && callbacks->on_negative_long != NULL)
            {
                callbacks->on_negative_long();
            }
        }
    }
}

void user_input_register_callbacks(const user_input_callbacks_t* cb)
{
    callbacks = cb;
}
