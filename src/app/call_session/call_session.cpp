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
#include "rgb_led_drv/rgb_led_drv.h"
#include "sd_drv/sd_drv.h"
#include "emb_dsp/vox.h"
// Application includes
#include "call_session_led_control.h"
#include "network/audio_stream/audio_stream.h"
#include "network/conn_manager/conn_manager.h"
#include "platform/audio_io/audio_io.h"
#include "platform/audio_playback/audio_playback.h"

/* ###### Private defines ###### */
#define AUDIO_BUFFER_SAMPLE_LEN AUDIO_IO_FRAME_SAMPLES

/* ###### Private functions ###### */

/* ###### Private variables ###### */

/* Hardware driver instances. */
static rgb_led_drv_t rgb_led_dev; // RGB LED for call status indication

/* DSP algorithm instances. */
static vox_t vox_instance; // Voice activity detection instance

/* ###### Public function implementation ###### */
void call_session_init_hardware()
{
    /* Audio Hardware Setup */
    if (audio_io_init() != AUDIO_IO_OK)
    {
        // TODO: + Implement proper error handling and recovery
        return;
    }

    if (audio_playback_init() != AUDIO_PLAYBACK_OK)
    {
        // TODO: + Implement proper error handling and recovery
        return;
    }

    /* Peripheral Hardware Setup */
    const rgb_led_drv_config_t rgb_led_config = {
        .red_pin = RGB_LED_RED_PIN,
        .green_pin = RGB_LED_GREEN_PIN,
        .blue_pin = RGB_LED_BLUE_PIN,
        .log =
            {
                .fn = app_base_log,
                .tag = "drv.rgb.led",
                .level = BASE_LOG_INFO,
            },
    };

    if (rgb_led_open(&rgb_led_dev, &rgb_led_config) != RGB_LED_DRV_OK)
    {
        // TODO: + Implement proper error handling and recovery
        return;
    }

    /* Voice Activity (VOX) Algorithm Setup */
    const vox_config_t vox_config = {
        .attack_threshold = 0.015f,
        .release_threshold = 0.010f,
        .attack_time_ms = 5.0f,
        .release_time_ms = 50.0f,
        .sample_rate = AUDIO_IO_SYSTEM_SAMPLE_RATE_HZ};

    if (vox_open(&vox_instance, &vox_config) != VOX_OK)
    {
        // TODO: + Implement proper error handling and recovery
        return;
    }
}

void call_session_init_network()
{
    /* Network Setup delegated to audio_stream */
    audio_stream_init_network();
}

void call_session_loop()
{
    (void)rgb_led_loop(&rgb_led_dev);
    audio_stream_loop();
}

void call_session_incoming_loop()
{
    (void)rgb_led_loop(&rgb_led_dev);
    audio_playback_play(AUDIO_PLAYBACK_INCOMING);
}

void call_session_outgoing_loop()
{
    (void)rgb_led_loop(&rgb_led_dev);
    audio_playback_play(AUDIO_PLAYBACK_OUTGOING);
}

void call_session_connect_loop()
{
    (void)rgb_led_loop(&rgb_led_dev);
    conn_manager_loop();
}

void call_session_set_remote_ip(IPAddress ip)
{
    audio_stream_set_remote_ip(ip);
}

void call_session_led_set_incoming()
{
    rgb_led_set_pulse_interval(&rgb_led_dev, RGB_LED_PULSE_INTERVAL_FAST);
    rgb_led_set_color(&rgb_led_dev, RGB_LED_COLOR_PURPLE);
}

void call_session_led_set_outgoing()
{
    rgb_led_set_pulse_interval(&rgb_led_dev, RGB_LED_PULSE_INTERVAL_SLOW);
    rgb_led_set_color(&rgb_led_dev, RGB_LED_COLOR_GREEN);
}

void call_session_led_set_during_call()
{
    rgb_led_set_pulse_interval(&rgb_led_dev, RGB_LED_PULSE_INTERVAL_ALWAYS_ON);
    rgb_led_set_color(&rgb_led_dev, RGB_LED_COLOR_GREEN);
}

void call_session_led_set_connecting()
{
    rgb_led_set_pulse_interval(&rgb_led_dev, RGB_LED_PULSE_INTERVAL_SLOW);
    rgb_led_set_color(&rgb_led_dev, RGB_LED_COLOR_BLUE);
}

void call_session_led_set_off()
{
    rgb_led_force_off(&rgb_led_dev);
}

void call_session_clear_audio_buffers()
{
    audio_io_clear_buffers();
    vox_reset(&vox_instance);
}

void call_session_flush_network_buffers()
{
    audio_stream_flush_rx();
}

void call_session_reset_audio_files()
{
    audio_playback_reset_files();
}

void call_session_set_role_sender()
{
    call_session_clear_audio_buffers();
    call_session_flush_network_buffers();
    audio_stream_set_role_sender();
}

void call_session_set_role_receiver()
{
    call_session_clear_audio_buffers();
    call_session_flush_network_buffers();
    audio_stream_set_role_receiver();
}