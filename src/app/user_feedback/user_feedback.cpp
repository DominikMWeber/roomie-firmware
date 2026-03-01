/** @file user_feedback.cpp
 *
 * @brief Application-level user feedback (LED, buzzer, etc.) output implementation.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2026 Dominik Weber. All rights reserved.
 */

#include "user_feedback.h"
#include "peripheral_config.h"
#include "logging/app_base_log.h"
#include "rgb_ws2812_drv/rgb_ws2812_drv.h"

/* ###### Private defines ###### */

/* ###### Private variables ###### */
static user_feedback_state_t current_state = USER_FEEDBACK_OFF;
static rgb_ws2812_drv_t rgb_led_dev;

/* ###### Private functions ###### */

/* ###### Public function implementation ###### */
void user_feedback_init()
{
    const rgb_ws2812_drv_config_t rgb_led_config = {
        .data_pin = RGB_LED_PIN,
        .log =
            {
                .fn = app_base_log,
                .tag = "drv.rgb.led",
                .level = BASE_LOG_INFO,
            },
    };

    rgb_ws2812_open(&rgb_led_dev, &rgb_led_config);

    current_state = USER_FEEDBACK_OFF;
    rgb_ws2812_force_off(&rgb_led_dev);
}

void user_feedback_loop_update()
{
    if (current_state != USER_FEEDBACK_OFF)
    {
        (void)rgb_ws2812_loop(&rgb_led_dev);
    }
}

void user_feedback_set_state(user_feedback_state_t state)
{
    if (state == current_state)
    {
        return;
    }

    current_state = state;

    switch (state)
    {
    case USER_FEEDBACK_OFF:
    {
        rgb_ws2812_force_off(&rgb_led_dev);
        break;
    }
    case USER_FEEDBACK_CONNECTING:
    {
        rgb_ws2812_set_pulse_interval(&rgb_led_dev, RGB_WS2812_PULSE_INTERVAL_SLOW);
        rgb_ws2812_set_color(&rgb_led_dev, RGB_WS2812_COLOR_BLUE);
        break;
    }
    case USER_FEEDBACK_INCOMING_CALL:
    {
        rgb_ws2812_set_pulse_interval(&rgb_led_dev, RGB_WS2812_PULSE_INTERVAL_FAST);
        rgb_ws2812_set_color(&rgb_led_dev, RGB_WS2812_COLOR_PURPLE);
        break;
    }
    case USER_FEEDBACK_OUTGOING_CALL:
    {
        rgb_ws2812_set_pulse_interval(&rgb_led_dev, RGB_WS2812_PULSE_INTERVAL_SLOW);
        rgb_ws2812_set_color(&rgb_led_dev, RGB_WS2812_COLOR_GREEN);
        break;
    }
    case USER_FEEDBACK_DURING_CALL:
    {
        rgb_ws2812_set_pulse_interval(&rgb_led_dev, RGB_WS2812_PULSE_INTERVAL_ALWAYS_ON);
        rgb_ws2812_set_color(&rgb_led_dev, RGB_WS2812_COLOR_GREEN);
        break;
    }
    case USER_FEEDBACK_DURING_CALL:
    {
        rgb_ws2812_set_pulse_interval(&rgb_led_dev, RGB_WS2812_PULSE_INTERVAL_ALWAYS_ON);
        rgb_ws2812_set_color(&rgb_led_dev, RGB_WS2812_COLOR_GREEN);
        break;
    }
    default:
        break;
    }
}
