/** @file user_feedback.cpp
 *
 * @brief Application-level user feedback (LED, buzzer, etc.) output
 * implementation.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2026 Dominik Weber. All rights reserved.
 */

#include "user_feedback.h"
#include "peripheral_config.h"
#include <stdbool.h>
#define APP_LOG_TAG "app.user.feedback"
#include "logging/app_base_log.h"
#include "logging/app_log.h"
#include "rgb_ws2812_drv/rgb_ws2812_drv.h"

/* ###### Private defines ###### */

/* ###### Private variables ###### */
static user_feedback_state_t current_state = USER_FEEDBACK_OFF;
static rgb_ws2812_drv_t      rgb_led_dev;

/* ###### Private functions ###### */
static const char* user_feedback_state_to_str(user_feedback_state_t state);

/* ###### Public function implementation ###### */
int user_feedback_init()
{
    const rgb_ws2812_drv_config_t rgb_led_config = {
        .data_pin = RGB_LED_PIN,
        .log =
            {
                .fn    = app_base_log,
                .tag   = "drv.rgb.led",
                .level = BASE_LOG_INFO,
            },
    };

    if (rgb_ws2812_open(&rgb_led_dev, &rgb_led_config) != RGB_WS2812_DRV_OK)
    {
        APP_LOGE("Failed to open RGB user feedback driver.");
        return USER_FEEDBACK_ERROR;
    }

    current_state = USER_FEEDBACK_OFF;

    if (rgb_ws2812_force_off(&rgb_led_dev) != RGB_WS2812_DRV_OK)
    {
        APP_LOGE("Failed to force RGB LED off during user feedback init.");
        return USER_FEEDBACK_ERROR;
    }

    APP_LOGI("Hardware for user feedback initialized.");

    return USER_FEEDBACK_OK;
}

void user_feedback_loop_update()
{
    static bool rgb_loop_error_latched = false;

    if (current_state != USER_FEEDBACK_OFF)
    {
        if (rgb_ws2812_update(&rgb_led_dev) != RGB_WS2812_DRV_OK)
        {
            if (rgb_loop_error_latched == false)
            {
                rgb_loop_error_latched = true;

                APP_LOGE("Updating RGB LED failed.");

                // TODO_ERROR: *soft* error to error handling module queue once
            }
        }
        else if (rgb_loop_error_latched == true)
        {
            rgb_loop_error_latched = false;
            APP_LOGI("RGB LED update recovered.");
        }
    }
}

int user_feedback_set_state(user_feedback_state_t state)
{
    int result = RGB_WS2812_DRV_OK;

    if (state == current_state)
    {
        return USER_FEEDBACK_OK;
    }

    APP_LOGI("Transition: [%s] -> [%s]",
             user_feedback_state_to_str(current_state),
             user_feedback_state_to_str(state));

    switch (state)
    {
    case USER_FEEDBACK_OFF:
    {
        result = rgb_ws2812_force_off(&rgb_led_dev);
        break;
    }
    case USER_FEEDBACK_CONNECTING:
    {
        result = rgb_ws2812_set_pulse_interval(&rgb_led_dev,
                                               RGB_WS2812_PULSE_INTERVAL_SLOW);

        if (result == RGB_WS2812_DRV_OK)
        {
            result = rgb_ws2812_set_color(&rgb_led_dev, RGB_WS2812_COLOR_BLUE);
        }

        break;
    }
    case USER_FEEDBACK_INCOMING_CALL:
    {
        result = rgb_ws2812_set_pulse_interval(&rgb_led_dev,
                                               RGB_WS2812_PULSE_INTERVAL_FAST);

        if (result == RGB_WS2812_DRV_OK)
        {
            result =
                rgb_ws2812_set_color(&rgb_led_dev, RGB_WS2812_COLOR_PURPLE);
        }

        break;
    }
    case USER_FEEDBACK_OUTGOING_CALL:
    {
        result = rgb_ws2812_set_pulse_interval(&rgb_led_dev,
                                               RGB_WS2812_PULSE_INTERVAL_SLOW);

        if (result == RGB_WS2812_DRV_OK)
        {
            result = rgb_ws2812_set_color(&rgb_led_dev, RGB_WS2812_COLOR_GREEN);
        }

        break;
    }
    case USER_FEEDBACK_DURING_CALL:
    {
        result = rgb_ws2812_set_pulse_interval(
            &rgb_led_dev, RGB_WS2812_PULSE_INTERVAL_ALWAYS_ON);

        if (result == RGB_WS2812_DRV_OK)
        {
            result = rgb_ws2812_set_color(&rgb_led_dev, RGB_WS2812_COLOR_GREEN);
        }

        break;
    }
    case USER_FEEDBACK_NON_RECOVERABLE:
    {
        result = rgb_ws2812_set_pulse_interval(
            &rgb_led_dev, RGB_WS2812_PULSE_INTERVAL_ALWAYS_ON);

        if (result == RGB_WS2812_DRV_OK)
        {
            result = rgb_ws2812_set_color(&rgb_led_dev, RGB_WS2812_COLOR_RED);
        }

        break;
    }
    case USER_FEEDBACK_NOTIFY:
    {
        result = rgb_ws2812_set_pulse_interval(&rgb_led_dev,
                                               RGB_WS2812_PULSE_INTERVAL_FAST);

        if (result == RGB_WS2812_DRV_OK)
        {
            result =
                rgb_ws2812_set_color(&rgb_led_dev, RGB_WS2812_COLOR_YELLOW);
        }

        break;
    }
    default:
    {
        APP_LOGE("Invalid user feedback state: %d", (int)state);
        return USER_FEEDBACK_ERROR;
    }
    }

    if (result != RGB_WS2812_DRV_OK)
    {
        APP_LOGE("Failed applying user feedback state: %s",
                 user_feedback_state_to_str(state));
        return USER_FEEDBACK_ERROR;
    }

    current_state = state;

    return USER_FEEDBACK_OK;
}

/**
 * @brief   Convert user feedback state enum to human-readable string.
 *
 * @param[in]   state   User feedback state identifier.
 *
 * @return  Constant string representation of the state.
 */
static const char* user_feedback_state_to_str(user_feedback_state_t state)
{
    switch (state)
    {
    case USER_FEEDBACK_OFF:
    {
        return "Off";
    }
    case USER_FEEDBACK_CONNECTING:
    {
        return "Connecting";
    }
    case USER_FEEDBACK_INCOMING_CALL:
    {
        return "Incoming";
    }
    case USER_FEEDBACK_OUTGOING_CALL:
    {
        return "Outgoing";
    }
    case USER_FEEDBACK_DURING_CALL:
    {
        return "During Call";
    }
    case USER_FEEDBACK_NON_RECOVERABLE:
    {
        return "Non-Recoverable";
    }
    case USER_FEEDBACK_NOTIFY:
    {
        return "Notify";
    }
    default:
    {
        return "Unknown";
    }
    }
}
