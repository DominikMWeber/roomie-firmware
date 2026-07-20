/** @file call_runtime.c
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
#include "logging/app_base_log.h"
#include "logging/app_log.h"
// Application includes
#include "app/user_feedback/user_feedback.h"
#include "network/audio_stream/audio_stream.h"
#include "network/conn_manager/conn_manager.h"
#include "platform/audio_io/audio_io.h"
#include "platform/audio_pipeline/audio_frame.h"
#include "platform/audio_playback/audio_playback.h"

/* ###### Private defines ###### */

/* ###### Private functions ###### */

/* ###### Private variables ###### */
static bool                  one_shot_tone_pending = false;
static bool                  one_shot_tone_active  = false;
static audio_playback_tone_t pending_tone          = AUDIO_PLAYBACK_REJECT;
static audio_playback_tone_t active_tone           = AUDIO_PLAYBACK_REJECT;
static bool                  notify_tone_active    = false;
static bool                  notify_error_latched  = false;

/* ###### Public function implementation ###### */
int call_runtime_init_hardware()
{
    /* Audio Hardware Setup */
    if (audio_io_init() != AUDIO_IO_OK)
    {
        APP_LOGE("Error initializing audio io platform.");
        return CALL_RUNTIME_ERROR;
    }

    if (audio_playback_init() != AUDIO_PLAYBACK_OK)
    {
        APP_LOGE("Error initializing audio playback platform.");
        return CALL_RUNTIME_ERROR;
    }

    APP_LOGI("Hardware for call runtime initialized.");

    return CALL_RUNTIME_OK;
}

int call_runtime_init_stream()
{
    if (audio_stream_init() != AUDIO_STREAM_OK)
    {
        return CALL_RUNTIME_ERROR;
    }
    return CALL_RUNTIME_OK;
}

void call_runtime_stream_loop_update() { audio_stream_loop(); }

void call_runtime_incoming_loop_update()
{
    static bool incoming_loop_tone_error_latched = false;

    if (audio_playback_play(AUDIO_PLAYBACK_INCOMING) == AUDIO_PLAYBACK_ERROR)
    {
        if (incoming_loop_tone_error_latched == false)
        {
            APP_LOGE("Incoming loop tone playback failed.");
            incoming_loop_tone_error_latched = true;
        }
    }
    else
    {
        incoming_loop_tone_error_latched = false;
    }
}

void call_runtime_outgoing_loop_update()
{
    static bool outgoing_loop_tone_error_latched = false;

    if (audio_playback_play(AUDIO_PLAYBACK_OUTGOING) == AUDIO_PLAYBACK_ERROR)
    {
        if (outgoing_loop_tone_error_latched == false)
        {
            APP_LOGE("Outgoing loop tone playback failed.");
            outgoing_loop_tone_error_latched = true;
        }
    }
    else
    {
        outgoing_loop_tone_error_latched = false;
    }
}

void call_runtime_ready_loop_update()
{
    static bool one_shot_tone_error_latched =
        false; // Latched to avoid spamming logs if one-shot tone playback fails
               // for some reason (e.g. SD card read error)

    if (one_shot_tone_active == false && one_shot_tone_pending == true)
    {
        active_tone                 = pending_tone;
        one_shot_tone_pending       = false;
        one_shot_tone_active        = true;
        one_shot_tone_error_latched = false;

        if (audio_playback_reset_file(active_tone) != AUDIO_PLAYBACK_OK)
        {
            APP_LOGE("Failed to reset one-shot tone file before playback.");
            one_shot_tone_active = false;
        }
    }

    if (one_shot_tone_active == true)
    {
        int playback_status = audio_playback_play(active_tone);

        if (playback_status == AUDIO_PLAYBACK_ERROR)
        {
            if (one_shot_tone_error_latched == false)
            {
                APP_LOGE("One-shot tone playback failed.");
                one_shot_tone_error_latched = true;
            }

            one_shot_tone_active = false;
        }
        else if (playback_status == AUDIO_PLAYBACK_EOF)
        {
            one_shot_tone_error_latched = false;
            one_shot_tone_active        = false;
        }
    }
}

int call_runtime_start_notify_tone()
{
    if (audio_playback_reset_file(AUDIO_PLAYBACK_NOTIFY) != AUDIO_PLAYBACK_OK)
    {
        APP_LOGE("Failed to reset notify tone file before playback.");
        notify_tone_active = false;
        return CALL_RUNTIME_ERROR;
    }

    notify_tone_active   = true;
    notify_error_latched = false;

    return CALL_RUNTIME_OK;
}

int call_runtime_notify_loop_update()
{
    if (notify_tone_active == false)
    {
        return AUDIO_PLAYBACK_OK;
    }

    int playback_status = audio_playback_play(AUDIO_PLAYBACK_NOTIFY);

    if (playback_status == AUDIO_PLAYBACK_ERROR)
    {
        if (notify_error_latched == false)
        {
            APP_LOGE("Notify tone playback failed.");
            notify_error_latched = true;
        }

        notify_tone_active = false;
        return AUDIO_PLAYBACK_ERROR;
    }

    if (playback_status == AUDIO_PLAYBACK_EOF)
    {
        notify_tone_active   = false;
        notify_error_latched = false;
        return AUDIO_PLAYBACK_EOF;
    }

    notify_error_latched = false;
    return AUDIO_PLAYBACK_OK;
}

void call_runtime_stop_notify_tone()
{
    notify_tone_active   = false;
    notify_error_latched = false;

    if (audio_playback_reset_file(AUDIO_PLAYBACK_NOTIFY) != AUDIO_PLAYBACK_OK)
    {
        APP_LOGE("Failed to reset notify tone file on stop.");
    }
}

void call_runtime_set_remote_ip(uint32_t ip) { audio_stream_set_remote_ip(ip); }

void call_runtime_clear_audio_buffers()
{
    audio_io_clear_buffers();
    audio_stream_flush_all();
}

void call_runtime_reset_loop_tones()
{
    if (audio_playback_reset_file(AUDIO_PLAYBACK_INCOMING) != AUDIO_PLAYBACK_OK)
    {
        APP_LOGE("Failed to reset incoming loop tone file.");
    }

    if (audio_playback_reset_file(AUDIO_PLAYBACK_OUTGOING) != AUDIO_PLAYBACK_OK)
    {
        APP_LOGE("Failed to reset outgoing loop tone file.");
    }
}

void call_runtime_cancel_one_shot_tones()
{
    one_shot_tone_pending = false;
    one_shot_tone_active  = false;
}

void call_runtime_reset_audio_playback()
{
    call_runtime_reset_loop_tones();
    call_runtime_cancel_one_shot_tones();
    call_runtime_stop_notify_tone();
}

void call_runtime_request_one_shot_tone(audio_playback_tone_t tone)
{
    if (tone == AUDIO_PLAYBACK_STARTUP || tone == AUDIO_PLAYBACK_REJECT)
    {
        pending_tone          = tone;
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
