/** @file call_session.cpp
 *
 * @brief This module establishes and maintains a call session.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

/* ###### Includes ###### */
#include "call_session.h"
// Logging includes
#define APP_LOG_TAG "app.call.session"
#include "logging/app_log.h"
#include "logging/app_base_log.h"
// Library includes
#include "peripheral_config.h"
#include "rgb_ws2812_drv/rgb_ws2812_drv.h"
#include "sd_drv/sd_drv.h"
// Application includes
#include "call_session_led_control.h"
#include "network/audio_stream/audio_stream.h"
#include "network/conn_manager/conn_manager.h"
#include "platform/audio_pipeline/audio_frame.h"
#include "platform/audio_io/audio_io.h"
#include "platform/audio_playback/audio_playback.h"

/* ###### Private defines ###### */

/* ###### Private functions ###### */

/* ###### Private variables ###### */

/* Hardware driver instances. */
static rgb_ws2812_drv_t rgb_led_dev; // RGB LED for call status indication

/* ###### Public function implementation ###### */
void call_session_init_hw()
{
    /* Audio Hardware Setup */
    if (audio_io_init() != AUDIO_IO_OK) // TODO: Shouldnt this be done in audio_stream?
    {
        // TODO: + Implement proper error handling and recovery
        APP_LOGE("Error initializing audio io platform.");
        return;
    }

    if (audio_playback_init() != AUDIO_PLAYBACK_OK)
    {
        // TODO: + Implement proper error handling and recovery
        APP_LOGE("Error initializing audio playback platform.");
        return;
    }

    /* Peripheral Hardware Setup */
    const rgb_ws2812_drv_config_t rgb_led_config = {
        .data_pin = RGB_LED_PIN,
        .log =
            {
                .fn = app_base_log,
                .tag = "drv.rgb.led",
                .level = BASE_LOG_INFO,
            },
    };

    if (rgb_ws2812_open(&rgb_led_dev, &rgb_led_config) != RGB_WS2812_DRV_OK)
    {
        // TODO: + Implement proper error handling and recovery
        APP_LOGE("Error initializing RGB LED platform.");
        return;
    }

    APP_LOGI("Hardware for call session initialized.");
}

void call_session_init_nw()
{
    audio_stream_init();
}

void call_session_loop()
{
    (void)rgb_ws2812_loop(&rgb_led_dev);
    audio_stream_loop();
}

void call_session_incoming_loop()
{
    (void)rgb_ws2812_loop(&rgb_led_dev);
    audio_playback_play(AUDIO_PLAYBACK_INCOMING);
}

void call_session_outgoing_loop()
{
    (void)rgb_ws2812_loop(&rgb_led_dev);
    audio_playback_play(AUDIO_PLAYBACK_OUTGOING);
}

void call_session_connect_loop()
{
    (void)rgb_ws2812_loop(&rgb_led_dev);
    conn_manager_loop();
}

void call_session_set_remote_ip(IPAddress ip)
{
    audio_stream_set_remote_ip(ip);
}

void call_session_led_set_incoming()
{
    rgb_ws2812_set_pulse_interval(&rgb_led_dev, RGB_WS2812_PULSE_INTERVAL_FAST);
    rgb_ws2812_set_color(&rgb_led_dev, RGB_WS2812_COLOR_PURPLE);
}

void call_session_led_set_outgoing()
{
    rgb_ws2812_set_pulse_interval(&rgb_led_dev, RGB_WS2812_PULSE_INTERVAL_SLOW);
    rgb_ws2812_set_color(&rgb_led_dev, RGB_WS2812_COLOR_GREEN);
}

void call_session_led_set_during_call()
{
    rgb_ws2812_set_pulse_interval(&rgb_led_dev, RGB_WS2812_PULSE_INTERVAL_ALWAYS_ON);
    rgb_ws2812_set_color(&rgb_led_dev, RGB_WS2812_COLOR_GREEN);
}

void call_session_led_set_connecting()
{
    rgb_ws2812_set_pulse_interval(&rgb_led_dev, RGB_WS2812_PULSE_INTERVAL_SLOW);
    rgb_ws2812_set_color(&rgb_led_dev, RGB_WS2812_COLOR_BLUE);
}

void call_session_led_set_off()
{
    rgb_ws2812_force_off(&rgb_led_dev);
}

void call_session_clear_audio_buffers()
{
    audio_io_clear_buffers();
    audio_stream_flush_all();
}

void call_session_reset_audio_files()
{
    audio_playback_reset_files();
}

void call_session_set_role_sender()
{
    call_session_clear_audio_buffers();
    audio_stream_set_role_sender();
}

void call_session_set_role_receiver()
{
    call_session_clear_audio_buffers();
    audio_stream_set_role_receiver();
}