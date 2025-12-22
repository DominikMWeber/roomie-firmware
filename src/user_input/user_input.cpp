/** @file user_input.cpp
 *
 * @brief Implementation of user input handling module.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */
#include "user_input.h"
#include "peripheral_config.h"
#include <Arduino.h>

/* ###### Private defines ###### */

/* ###### Private variables ###### */

/* Button driver instances. */
static btn_drv_t green_button;
static const btn_drv_config_t green_cfg =
    {
        .gpio_pin = BTN_GREEN,
        .active_low = true,
        .pull_mode = BTN_DRV_INPUT_PULLUP};

static btn_drv_t red_button;
static const btn_drv_config_t red_cfg =
    {
        .gpio_pin = BTN_RED,
        .active_low = true,
        .pull_mode = BTN_DRV_INPUT_PULLUP};

/* Variables for factory reset logic. */
static unsigned long red_button_press_start = 0; // Button must be pressed for FACTORY_RESET_HOLD_TIME_MS milliseconds to trigger factory reset.
static bool factory_reset_triggered = false;

/* Callback pointers for button press events */
static user_input_on_positive_pressed_cb_t on_positive_pressed_cb = NULL;
static user_input_on_positive_released_cb_t on_positive_released_cb = NULL;
static user_input_on_negative_cb_t on_negative_cb = NULL;
static user_input_on_negative_long_cb_t on_negative_long_cb = NULL;

/* ###### Private functions ###### */

/* ###### Public functions ###### */
int user_input_init()
{
    /* Initialize button drivers */
    if (btn_drv_open(&green_button, &green_cfg) != BTN_DRV_OK)
    {
        Serial.println("[USER_INPUT] Failed to initialize green button");
        return USER_INPUT_ERROR;
    }

    if (btn_drv_open(&red_button, &red_cfg) != BTN_DRV_OK)
    {
        Serial.println("[USER_INPUT] Failed to initialize red button");
        return USER_INPUT_ERROR;
    }

    red_button_press_start = 0;
    factory_reset_triggered = false;

    Serial.println("[USER_INPUT] Initialized");
    return USER_INPUT_OK;
}

void user_input_update()
{
    /* Update button debouncing. */
    btn_drv_update_debounce();

    /* Read button edges. */
    btn_drv_edge_t green_edges = btn_drv_get_edges(&green_button);
    btn_drv_edge_t red_edges = btn_drv_get_edges(&red_button);

    /* Green Button Logic. */
    if (green_edges.pressed_edge)
    {
        /* FSM fires relevant events for green button press. See FSM code. */
        if (NULL != on_positive_pressed_cb)
        {
            on_positive_pressed_cb();
        }
    }

    if (green_edges.released_edge)
    {
        /* FSM fires relevant events for green button press. See FSM code. */
        if (NULL != on_positive_released_cb)
        {
            on_positive_released_cb();
        }
    }

    /* Red Button Logic. */
    if (red_edges.pressed_edge)
    {
        /* Start tracking hold time for factory reset. */
        red_button_press_start = millis();
        factory_reset_triggered = false;
    }

    if (red_edges.released_edge)
    {
        /* FSM fires relevant events for red button press. See FSM code. */
        if (NULL != on_negative_cb)
        {
            on_negative_cb();
        }

        /* Reset hold tracking for factory reset. */
        red_button_press_start = 0;
        factory_reset_triggered = false;
    }

    /* Check for long red button press (will be used for factory reset) */
    if (0 < red_button_press_start && false == factory_reset_triggered)
    {
        unsigned long hold_duration = millis() - red_button_press_start;

        if (FACTORY_RESET_HOLD_TIME_MS <= hold_duration)
        {
            factory_reset_triggered = true;

            if (NULL != on_negative_long_cb)
            {
                on_negative_long_cb();
            }
        }
    }
}

void user_input_register_on_positive_pressed(user_input_on_positive_pressed_cb_t cb)
{
    on_positive_pressed_cb = cb;
}

void user_input_register_on_positive_released(user_input_on_positive_released_cb_t cb)
{
    on_positive_released_cb = cb;
}

void user_input_register_on_negative(user_input_on_negative_cb_t cb)
{
    on_negative_cb = cb;
}

void user_input_register_on_negative_long(user_input_on_negative_long_cb_t cb)
{
    on_negative_long_cb = cb;
}
