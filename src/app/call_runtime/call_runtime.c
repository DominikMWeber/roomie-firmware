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
#include "app/fsm/fsm.h"
#include "app/user_feedback/user_feedback.h"
#include "error_handling/error_handling.h"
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

/* ###### Private function implementation ###### */

/**
 * @brief   Report a fatal audio playback failure to the FSM.
 *
 * Any audio_playback_* failure in this module is treated as unrecoverable:
 * the underlying failure (e.g. SD card fault) affects every call state, so
 * there is no reliable fallback other than parking the FSM until a manual
 * factory reset.
 *
 * @param[in]   detail  Static string describing what failed (for logging).
 */
static void call_runtime_report_fatal_audio_error(const char* detail)
{
    APP_LOGE("Fatal audio playback error: %s", detail);
    app_set_last_error(APP_ERROR_AUDIO_PLAYBACK_RUNTIME, detail);

    fsm_event_t evt = {.sig = NON_RECOVERABLE_SIG, .from_local = true};
    fsm_dispatch(&evt);
}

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
    if (audio_playback_play(AUDIO_PLAYBACK_INCOMING) == AUDIO_PLAYBACK_ERROR)
    {
        call_runtime_report_fatal_audio_error(
            "Incoming loop tone playback failed.");
    }
}

void call_runtime_outgoing_loop_update()
{
    if (audio_playback_play(AUDIO_PLAYBACK_OUTGOING) == AUDIO_PLAYBACK_ERROR)
    {
        call_runtime_report_fatal_audio_error(
            "Outgoing loop tone playback failed.");
    }
}

void call_runtime_ready_loop_update()
{
    if (one_shot_tone_active == false && one_shot_tone_pending == true)
    {
        active_tone           = pending_tone;
        one_shot_tone_pending = false;
        one_shot_tone_active  = true;

        if (audio_playback_reset_file(active_tone) != AUDIO_PLAYBACK_OK)
        {
            one_shot_tone_active = false;
            call_runtime_report_fatal_audio_error(
                "Failed to reset one-shot tone file before playback.");
        }
    }

    if (one_shot_tone_active == true)
    {
        int playback_status = audio_playback_play(active_tone);

        if (playback_status == AUDIO_PLAYBACK_ERROR)
        {
            one_shot_tone_active = false;
            call_runtime_report_fatal_audio_error(
                "One-shot tone playback failed.");
        }
        else if (playback_status == AUDIO_PLAYBACK_EOF)
        {
            one_shot_tone_active = false;
        }
    }
}

int call_runtime_start_notify_tone()
{
    if (audio_playback_reset_file(AUDIO_PLAYBACK_NOTIFY) != AUDIO_PLAYBACK_OK)
    {
        notify_tone_active = false;
        call_runtime_report_fatal_audio_error(
            "Failed to reset notify tone file before playback.");
        return CALL_RUNTIME_ERROR;
    }

    notify_tone_active = true;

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
        notify_tone_active = false;
        call_runtime_report_fatal_audio_error("Notify tone playback failed.");
        return AUDIO_PLAYBACK_ERROR;
    }

    if (playback_status == AUDIO_PLAYBACK_EOF)
    {
        notify_tone_active = false;
        return AUDIO_PLAYBACK_EOF;
    }

    return AUDIO_PLAYBACK_OK;
}

void call_runtime_stop_notify_tone()
{
    notify_tone_active = false;

    if (audio_playback_reset_file(AUDIO_PLAYBACK_NOTIFY) != AUDIO_PLAYBACK_OK)
    {
        call_runtime_report_fatal_audio_error(
            "Failed to reset notify tone file on stop.");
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
        call_runtime_report_fatal_audio_error(
            "Failed to reset incoming loop tone file.");
    }

    if (audio_playback_reset_file(AUDIO_PLAYBACK_OUTGOING) != AUDIO_PLAYBACK_OK)
    {
        call_runtime_report_fatal_audio_error(
            "Failed to reset outgoing loop tone file.");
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
