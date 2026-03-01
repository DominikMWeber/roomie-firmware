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
static bool one_shot_tone_pending = false;
static bool one_shot_tone_active = false;
static audio_playback_tone_t pending_tone = AUDIO_PLAYBACK_REJECT;
static audio_playback_tone_t active_tone = AUDIO_PLAYBACK_REJECT;

/* ###### Public function implementation ###### */
void call_runtime_init_hardware()
{
    /* Audio Hardware Setup */
    if (audio_io_init() != AUDIO_IO_OK)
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

void call_runtime_init_stream()
{
    audio_stream_init();
}

void call_runtime_stream_loop_update()
{
    audio_stream_loop();
}

void call_runtime_incoming_loop_update()
{
    audio_playback_play(AUDIO_PLAYBACK_INCOMING);
}

void call_runtime_outgoing_loop_update()
{
    audio_playback_play(AUDIO_PLAYBACK_OUTGOING);
}

void call_runtime_ready_loop_update()
{
    if (one_shot_tone_active == false && one_shot_tone_pending == true)
    {
        active_tone = pending_tone;
        one_shot_tone_pending = false;
        one_shot_tone_active = true;
        audio_playback_reset_file(active_tone);
    }

    if (one_shot_tone_active == true)
    {
        int playback_status = audio_playback_play(active_tone);

        if (playback_status == AUDIO_PLAYBACK_EOF || playback_status == AUDIO_PLAYBACK_ERROR)
        {
            one_shot_tone_active = false;
        }
    }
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

void call_runtime_reset_loop_tones()
{
    audio_playback_reset_file(AUDIO_PLAYBACK_INCOMING);
    audio_playback_reset_file(AUDIO_PLAYBACK_OUTGOING);
}

void call_runtime_cancel_one_shot_tones()
{
    one_shot_tone_pending = false;
    one_shot_tone_active = false;
}

void call_runtime_reset_audio_playback()
{
    call_runtime_reset_loop_tones();
    call_runtime_cancel_one_shot_tones();
}

void call_runtime_request_one_shot_tone(audio_playback_tone_t tone)
{
    if (tone == AUDIO_PLAYBACK_STARTUP || tone == AUDIO_PLAYBACK_REJECT)
    {
        pending_tone = tone;
        one_shot_tone_pending = true;
    }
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