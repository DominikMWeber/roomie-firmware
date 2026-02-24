/** @file call_runtime.cpp
 *
 * @brief This module establishes and maintains a call.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

/* ###### Includes ###### */
#include "call_runtime.h"
// Logging includes
#define APP_LOG_TAG "app.call.runtime"
#include "logging/app_log.h"
#include "logging/app_base_log.h"
// Application includes
#include "app/user_feedback/user_feedback.h"
#include "network/audio_stream/audio_stream.h"
#include "network/conn_manager/conn_manager.h"
#include "platform/audio_pipeline/audio_frame.h"
#include "platform/audio_io/audio_io.h"
#include "platform/audio_playback/audio_playback.h"

/* ###### Private defines ###### */

/* ###### Private functions ###### */

/* ###### Private variables ###### */

/* ###### Public function implementation ###### */
void call_runtime_init_hardware()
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

    APP_LOGI("Hardware for call runtime initialized.");
}

void call_runtime_init_network()
{
    audio_stream_init();
}

void call_runtime_loop()
{
    user_feedback_loop();
    audio_stream_loop();
}

void call_runtime_incoming_loop()
{
    user_feedback_loop();
    audio_playback_play(AUDIO_PLAYBACK_INCOMING);
}

void call_runtime_outgoing_loop()
{
    user_feedback_loop();
    audio_playback_play(AUDIO_PLAYBACK_OUTGOING);
}

void call_runtime_connect_loop()
{
    user_feedback_loop();
    conn_manager_loop();
}

void call_runtime_set_remote_ip(IPAddress ip)
{
    audio_stream_set_remote_ip(ip);
}

void call_runtime_clear_audio_buffers()
{
    audio_io_clear_buffers();
    audio_stream_flush_all();
}

void call_runtime_reset_audio_files()
{
    audio_playback_reset_files();
}

void call_runtime_set_role_sender()
{
    call_runtime_clear_audio_buffers();
    audio_stream_set_role_sender();
}

void call_runtime_set_role_receiver()
{
    call_runtime_clear_audio_buffers();
    audio_stream_set_role_receiver();
}