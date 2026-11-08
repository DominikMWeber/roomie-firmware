/* ###### Includes ###### */
#include "fsm_actions.h"
//
#define APP_LOG_TAG "app.fsm.actions"
#include "logging/app_log.h"
//
#include "app/call_runtime/call_runtime.h"
#include "app/user_feedback/user_feedback.h"
#include "error_handling/error_handling.h"
#include "fsm.h"
#include "network/coap_comm/coap_comm.h"
#include "network/conn_manager/conn_manager.h"
#include "platform/audio_playback/audio_playback.h"
#include "platform/fw_update/fw_update.h"
#include "platform/user_input/user_input.h"

#include <esp_timer.h> // For measuring timeouts in outgoing call state
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* ###### Private defines ###### */

#define OUTGOING_TIMEOUT_MS 30000UL

/* ###### Private functions ###### */

/* Internal transition functions. */
static void fsm_actions_handle_boot_entry();
static void fsm_actions_handle_fw_update_entry();
static void fsm_actions_handle_fw_update_to_init();
static void fsm_actions_handle_init_entry();
static void fsm_actions_handle_init_to_connect();
static void fsm_actions_handle_incoming_entry();
static void fsm_actions_handle_incoming_exit();
static void fsm_actions_handle_incoming_to_ready(bool);
static void fsm_actions_handle_incoming_to_duringcall();
static void fsm_actions_handle_outgoing_entry();
static void fsm_actions_handle_outgoing_exit();
static void fsm_actions_handle_outgoing_to_ready(bool);
static void fsm_actions_handle_outgoing_to_duringcall();
static void fsm_actions_handle_duringcall_entry();
static void fsm_actions_handle_duringcall_exit();
static void fsm_actions_handle_duringcall_to_ready(bool);
static void fsm_actions_handle_connect_entry();
static void fsm_actions_handle_connect_exit();
static void fsm_actions_handle_connect_to_ready();
static void fsm_actions_handle_non_recoverable_entry();
static void fsm_actions_handle_notify_entry();
static void fsm_actions_handle_notify_exit();

/* Callback functions linked to external modules. */
static void fsm_actions_handle_conn_manager_on_connected();
static void fsm_actions_handle_conn_manager_on_disconnected();
static void fsm_actions_handle_conn_manager_on_init_call_runtime();
static void fsm_actions_handle_conn_manager_on_fatal_error();
static void fsm_actions_handle_user_input_on_positive_pressed();
static void fsm_actions_handle_user_input_on_positive_released(bool);
static void fsm_actions_handle_user_input_on_positive_long();
static void fsm_actions_handle_user_input_on_negative();
static void fsm_actions_handle_user_input_on_negative_long();
static void fsm_actions_handle_coap_on_event(const coap_comm_event_t* event);
static void
fsm_actions_handle_coap_on_event_dropped(coap_comm_event_type_t dropped_type);
static void fsm_actions_reset_peer_ip_lock();

/* ###### Private variables ###### */
extern void system_boot(); // in main.cpp
extern void system_init(); // in main.cpp

/* Source of truth for current call peer identity within app/FSM context. */
static bool        peer_ip_locked         = false;
static coap_ipv4_t peer_ip                = {0};
static bool        startup_tone_requested = false;
static int64_t     outgoing_started_at_ms = 0;

static fsm_callbacks_t fsm_callbacks = {
    .on_boot_entry             = fsm_actions_handle_boot_entry,
    .on_fw_update_entry        = fsm_actions_handle_fw_update_entry,
    .on_fw_update_to_init      = fsm_actions_handle_fw_update_to_init,
    .on_init_entry             = fsm_actions_handle_init_entry,
    .on_init_to_connect        = fsm_actions_handle_init_to_connect,
    .on_incoming_entry         = fsm_actions_handle_incoming_entry,
    .on_incoming_exit          = fsm_actions_handle_incoming_exit,
    .on_incoming_to_ready      = fsm_actions_handle_incoming_to_ready,
    .on_incoming_to_duringcall = fsm_actions_handle_incoming_to_duringcall,
    .on_outgoing_entry         = fsm_actions_handle_outgoing_entry,
    .on_outgoing_exit          = fsm_actions_handle_outgoing_exit,
    .on_outgoing_to_ready      = fsm_actions_handle_outgoing_to_ready,
    .on_outgoing_to_duringcall = fsm_actions_handle_outgoing_to_duringcall,
    .on_duringcall_entry       = fsm_actions_handle_duringcall_entry,
    .on_duringcall_exit        = fsm_actions_handle_duringcall_exit,
    .on_duringcall_to_ready    = fsm_actions_handle_duringcall_to_ready,
    .on_connect_entry          = fsm_actions_handle_connect_entry,
    .on_connect_exit           = fsm_actions_handle_connect_exit,
    .on_connect_to_ready       = fsm_actions_handle_connect_to_ready,
    .on_non_recoverable_entry  = fsm_actions_handle_non_recoverable_entry,
    .on_notify_entry           = fsm_actions_handle_notify_entry,
    .on_notify_exit            = fsm_actions_handle_notify_exit,
};

static user_input_callbacks_t user_input_callbacks = {
    .on_positive_pressed  = fsm_actions_handle_user_input_on_positive_pressed,
    .on_positive_released = fsm_actions_handle_user_input_on_positive_released,
    .on_positive_long     = fsm_actions_handle_user_input_on_positive_long,
    .on_negative          = fsm_actions_handle_user_input_on_negative,
    .on_negative_long     = fsm_actions_handle_user_input_on_negative_long,
};

static conn_manager_callbacks_t conn_manager_callbacks = {
    .on_connected    = fsm_actions_handle_conn_manager_on_connected,
    .on_disconnected = fsm_actions_handle_conn_manager_on_disconnected,
    .on_init_call_runtime =
        fsm_actions_handle_conn_manager_on_init_call_runtime,
    .on_fatal_error = fsm_actions_handle_conn_manager_on_fatal_error,
};

static coap_comm_callbacks_t coap_comm_callbacks = {
    .on_event         = fsm_actions_handle_coap_on_event,
    .on_event_dropped = fsm_actions_handle_coap_on_event_dropped,
};

/* ###### Public function implementation ###### */
void fsm_actions_register_actions()
{
    /* Register FSM internal callbacks. */
    fsm_register_callbacks(&fsm_callbacks);

    /* Register connection manager callbacks. */
    conn_manager_register_callbacks(&conn_manager_callbacks);

    /* Register user input callbacks. */
    user_input_register_callbacks(&user_input_callbacks);

    /* Register CoAP communication callbacks. */
    coap_comm_register_callbacks(&coap_comm_callbacks);
}

/* ###### Private functions implementation ###### */
/**
 * @brief   Entry handler for boot FSM state.
 */
static void fsm_actions_handle_boot_entry()
{
    APP_LOGI("Entering state: [Boot]");

    system_boot();
}

/**
 * @brief   Entry handler for firmware-update FSM state.
 */
static void fsm_actions_handle_fw_update_entry()
{
    APP_LOGI("Entering state: [FW Update]");

    /* If no flash was inserted, dispatch FW_UPDATE_DONE_SIG ourselves -
     * fw_update knows nothing about the FSM. Otherwise fw_update_loop_update()
     * (driven from main.cpp's loop()) takes over. */
    if (fw_update_check_and_apply() == FW_UPDATE_RESULT_DONE)
    {
        fsm_event_t evt = {.sig = FW_UPDATE_DONE_SIG, .from_local = true};
        fsm_dispatch(&evt);
    }
}

/**
 * @brief   Transition action from firmware-update state to init state.
 */
static void fsm_actions_handle_fw_update_to_init()
{
    APP_LOGI("Transition: [FW Update] -> [Init]");
}

/**
 * @brief   Entry handler for init FSM state.
 */
static void fsm_actions_handle_init_entry()
{
    APP_LOGI("Entering state: [Init]");

    /* Rest of system init runs here, after the update check, so a broken
     * peripheral can never block a rescue update. May dispatch
     * NON_RECOVERABLE_SIG itself on failure. */
    system_init();

    if (fsm_get_state() == FSM_STATE_NON_RECOVERABLE)
    {
        return; /* Already parked - don't confirm a failed image healthy. */
    }

    fsm_event_t evt = {.sig = INIT_DONE_SIG, .from_local = true};
    fsm_dispatch(&evt);
}

/**
 * @brief   Transition action from init state to connect state.
 */
static void fsm_actions_handle_init_to_connect()
{
    APP_LOGI("Transition: [Init] -> [Connect]");

    /* Confirm health here, not at FSM_STATE_READY - that's gated behind WiFi
     * provisioning, and a reboot while waiting on a human there would
     * trigger a false bootloader rollback of a good image. */
    fw_update_confirm_boot_ok();
}

/**
 * @brief   Entry handler for incoming-call FSM state.
 */
static void fsm_actions_handle_incoming_entry()
{
    APP_LOGI("Entering state: [Incoming]");

    user_feedback_set_state(USER_FEEDBACK_INCOMING_CALL);
}

/**
 * @brief   Exit handler for incoming-call FSM state.
 */
static void fsm_actions_handle_incoming_exit()
{
    APP_LOGI("Exiting state: [Incoming]");

    user_feedback_set_state(USER_FEEDBACK_OFF);
    call_runtime_reset_loop_tones();
}

/**
 * @brief   Transition action from incoming-call state to ready state.
 *
 * @param[in]   from_local  True when transition was triggered locally.
 */
static void fsm_actions_handle_incoming_to_ready(bool from_local)
{
    APP_LOGI("Transition: [Incoming] -> [Ready]");

    call_runtime_request_one_shot_tone(AUDIO_PLAYBACK_REJECT);

    if (from_local == true)
    {
        coap_comm_publish(COAP_COMM_TX_REJECT);
    }

    fsm_actions_reset_peer_ip_lock();
}

/**
 * @brief   Transition action from incoming-call state to during-call state.
 */
static void fsm_actions_handle_incoming_to_duringcall()
{
    APP_LOGI("Transition: [Incoming] -> [During Call]");

    coap_comm_publish(COAP_COMM_TX_ACCEPT);
}

/**
 * @brief   Entry handler for outgoing-call FSM state.
 */
static void fsm_actions_handle_outgoing_entry()
{
    APP_LOGI("Entering state: [Outgoing]");

    coap_comm_publish(COAP_COMM_TX_CALLING);
    outgoing_started_at_ms =
        esp_timer_get_time() /
        1000; // For timeout measurement in outgoing call state.

    user_feedback_set_state(USER_FEEDBACK_OUTGOING_CALL);
}

/**
 * @brief   Exit handler for outgoing-call FSM state.
 */
static void fsm_actions_handle_outgoing_exit()
{
    APP_LOGI("Exiting state: [Outgoing]");

    outgoing_started_at_ms = 0; // Reset outgoing call timeout measurement
    user_feedback_set_state(USER_FEEDBACK_OFF);
    call_runtime_reset_loop_tones();
}

/**
 * @brief   Transition action from outgoing-call state to ready state.
 *
 * @param[in]   from_local  True when transition was triggered locally.
 */
static void fsm_actions_handle_outgoing_to_ready(bool from_local)
{
    APP_LOGI("Transition: [Outgoing] -> [Ready]");

    call_runtime_request_one_shot_tone(AUDIO_PLAYBACK_REJECT);

    if (from_local == true)
    {
        coap_comm_publish(COAP_COMM_TX_REJECT);
    }

    fsm_actions_reset_peer_ip_lock();
}

/**
 * @brief   Transition action from outgoing-call state to during-call state.
 */
static void fsm_actions_handle_outgoing_to_duringcall()
{
    APP_LOGI("Transition: [Outgoing] -> [During Call]");
}

/**
 * @brief   Entry handler for during-call FSM state.
 */
static void fsm_actions_handle_duringcall_entry()
{
    APP_LOGI("Entering state: [During Call]");

    call_runtime_clear_audio_buffers();

    if (peer_ip_locked == true)
    {
        uint32_t ip_u32;
        memcpy(&ip_u32, peer_ip.bytes, 4);
        call_runtime_set_remote_ip(ip_u32);
    }

    user_feedback_set_state(USER_FEEDBACK_DURING_CALL);
}

/**
 * @brief   Exit handler for during-call FSM state.
 */
static void fsm_actions_handle_duringcall_exit()
{
    APP_LOGI("Exiting state: [During Call]");

    call_runtime_clear_audio_buffers();
    user_feedback_set_state(USER_FEEDBACK_OFF);
}

/**
 * @brief   Transition action from during-call state to ready state.
 *
 * @param[in]   from_local  True when transition was triggered locally.
 */
static void fsm_actions_handle_duringcall_to_ready(bool from_local)
{
    APP_LOGI("Transition: [During Call] -> [Ready]");

    call_runtime_request_one_shot_tone(AUDIO_PLAYBACK_REJECT);

    if (from_local == true)
    {
        coap_comm_publish(COAP_COMM_TX_REJECT);
    }

    fsm_actions_reset_peer_ip_lock();
}

/**
 * @brief   Entry handler for connect FSM state.
 */
static void fsm_actions_handle_connect_entry()
{
    APP_LOGI("Entering state: [Connect]");

    user_feedback_set_state(USER_FEEDBACK_CONNECTING);
    conn_manager_reset();
    fsm_actions_reset_peer_ip_lock();
}

/**
 * @brief   Exit handler for connect FSM state.
 */
static void fsm_actions_handle_connect_exit()
{
    APP_LOGI("Exiting state: [Connect]");

    user_feedback_set_state(USER_FEEDBACK_OFF);
}

/**
 * @brief   Transition action from connect state to ready state.
 */
static void fsm_actions_handle_connect_to_ready()
{
    APP_LOGI("Transition: [Connect] -> [Ready]");

    if (startup_tone_requested == false)
    {
        startup_tone_requested = true;
        call_runtime_request_one_shot_tone(AUDIO_PLAYBACK_STARTUP);
    }
}

/**
 * @brief   Entry handler for non-recoverable FSM state.
 */
static void fsm_actions_handle_non_recoverable_entry()
{
    APP_LOGI("Entering state: [Non-Recoverable]");

    app_last_error_t last_error = app_get_last_error();
    APP_LOGE("Last error: %s (%s)", app_error_to_str(last_error.code),
             last_error.detail != NULL ? last_error.detail : "no detail");

    user_feedback_set_state(USER_FEEDBACK_NON_RECOVERABLE);

    // TODO: Set all output pins to defined state
}

/**
 * @brief   Connection manager callback: network connection established.
 */
static void fsm_actions_handle_conn_manager_on_connected()
{
    APP_LOGI("\"Connection Established\" callback received");

    fsm_event_t evt = {.sig = CONN_ESTABLISHED_SIG, .from_local = true};
    fsm_dispatch(&evt);
}

/**
 * @brief   Connection manager callback: network modules finished
 * initialization.
 */
static void fsm_actions_handle_conn_manager_on_init_call_runtime()
{
    APP_LOGI("\"Module Init Complete\" callback received");

    if (call_runtime_init_stream() != CALL_RUNTIME_OK)
    {
        APP_LOGE("Failed to initialize call runtime stream");

        app_set_last_error(APP_ERROR_AUDIO_STREAM_INIT, NULL);
        fsm_event_t evt = {.sig = NON_RECOVERABLE_SIG, .from_local = true};
        fsm_dispatch(&evt);
    }
}

/**
 * @brief   Connection manager callback: unrecoverable connection failure.
 */
static void fsm_actions_handle_conn_manager_on_fatal_error()
{
    APP_LOGI("\"Connection Fatal Error\" callback received");

    app_set_last_error(APP_ERROR_CONN_MANAGER_INIT, "captive portal start");
    fsm_event_t evt = {.sig = NON_RECOVERABLE_SIG, .from_local = true};
    fsm_dispatch(&evt);
}

/**
 * @brief   Connection manager callback: network connection lost.
 */
static void fsm_actions_handle_conn_manager_on_disconnected()
{
    APP_LOGI("\"Connection Lost\" callback received");

    fsm_event_t evt = {.sig = CONN_NO_CONN_SIG, .from_local = true};
    fsm_dispatch(&evt);
}

/**
 * @brief   User input callback: positive button pressed.
 *
 * Accepts an incoming call, or triggers an outgoing call.
 */
static void fsm_actions_handle_user_input_on_positive_pressed()
{
    APP_LOGI(
        "User positive input (pressed, triggered on edge) callback received");

    fsm_event_t acc = {.sig = HOST_ACCEPT_SIG, .from_local = true};
    fsm_dispatch(&acc);
}

/**
 * @brief   User input callback: positive button released.
 *
 * @param[in]   short_press  True if the button press was short (used for
 * notification trigger).
 */
static void fsm_actions_handle_user_input_on_positive_released(bool short_press)
{
    APP_LOGI(
        "User positive input (released, triggered on edge) callback received: "
        "short_press=%s",
        short_press ? "true" : "false");

    /* Short button press triggers notification signal in ready state. */
    if (short_press == true &&
        fsm_get_state() ==
            FSM_STATE_READY) // NOTE: Check for state is basically redundant, as
                             // the FSM ignores the event in other states, but
                             // it is a safety measure to avoid spamming the FSM
                             // during calls with realtime requirements.
    {
        /* Send local and remote notification event. */
        fsm_event_t evt = {.sig = HOST_NOTIFY_SIG, .from_local = true};
        fsm_dispatch(&evt);

        coap_comm_publish(COAP_COMM_TX_NOTIFY);
    }
}

static void fsm_actions_handle_user_input_on_positive_long()
{
    APP_LOGI("User positive input (long press) callback received");

    fsm_event_t req = {.sig = HOST_REQUEST_SIG, .from_local = true};
    fsm_dispatch(&req);
}

/**
 * @brief   User input callback: negative button pressed.
 */
static void fsm_actions_handle_user_input_on_negative()
{
    APP_LOGI("User negative input callback received");

    fsm_event_t evt = {.sig = HOST_REJECT_SIG, .from_local = true};
    fsm_dispatch(&evt);
}

/**
 * @brief   User input callback: long negative button press (factory reset).
 */
extern void system_factory_reset(); // in main.cpp

static void fsm_actions_handle_user_input_on_negative_long()
{
    APP_LOGI("User long negative input callback received");

    fsm_state_id_t fsm_state = fsm_get_state();

    if (fsm_state == FSM_STATE_READY || fsm_state == FSM_STATE_CONNECT ||
        fsm_state == FSM_STATE_NON_RECOVERABLE)
    {
        system_factory_reset();
    }
}

static void fsm_actions_handle_notify_entry()
{
    APP_LOGI("Entering state: [Notify]");

    /* On failure, call_runtime_start_notify_tone() already dispatches
     * NON_RECOVERABLE_SIG itself - nothing further to do here. */
    if (call_runtime_start_notify_tone() != CALL_RUNTIME_OK)
    {
        return;
    }

    user_feedback_set_state(USER_FEEDBACK_NOTIFY);
}

static void fsm_actions_handle_notify_exit()
{
    APP_LOGI("Exiting state: [Notify]");

    call_runtime_stop_notify_tone();
    call_runtime_clear_audio_buffers();

    user_feedback_set_state(USER_FEEDBACK_OFF);
}

/**
 * @brief   CoAP communication callback: incoming signaling event.
 *
 * Applies peer IP locking to keep call context bound to a single remote peer,
 * then maps CoAP events to FSM signals.
 *
 * @param[in]   event   Pointer to CoAP event payload.
 */
static void fsm_actions_handle_coap_on_event(const coap_comm_event_t* event)
{
    if (event == NULL)
    {
        return;
    }

    if (event->has_remote_ip == true)
    {
        if (peer_ip_locked == false)
        {
            peer_ip        = event->remote_ip;
            peer_ip_locked = true;

            uint32_t ip_u32;
            memcpy(&ip_u32, peer_ip.bytes, 4);
            call_runtime_set_remote_ip(ip_u32);
        }
        else if (memcmp(event->remote_ip.bytes, peer_ip.bytes, 4) != 0)
        {
            APP_LOGW(
                "Ignoring CoAP event from foreign peer IP during call context");
            return;
        }
    }

    fsm_event_t evt            = {.sig = INIT_SIG, .from_local = false};
    bool        dispatch_event = false;

    switch (event->type)
    {
    case COAP_COMM_EVT_PEER_REQUEST:
        evt.sig        = PEER_REQUEST_SIG;
        dispatch_event = true;
        break;

    case COAP_COMM_EVT_PEER_ACCEPT:
        evt.sig        = PEER_ACCEPT_SIG;
        dispatch_event = true;
        break;

    case COAP_COMM_EVT_PEER_REJECT:
        evt.sig        = PEER_REJECT_SIG;
        dispatch_event = true;
        break;

    case COAP_COMM_EVT_PEER_NOTIFY:
        evt.sig        = PEER_NOTIFY_SIG;
        dispatch_event = true;
        break;

    default:
        return;
    }

    if (dispatch_event == true)
    {
        fsm_dispatch(&evt);
    }
}

/**
 * @brief   CoAP communication callback: dropped event.
 *
 * @param[in]   dropped_type  Type of event that was dropped.
 */
static void
fsm_actions_handle_coap_on_event_dropped(coap_comm_event_type_t dropped_type)
{
    APP_LOGW("CoAP event dropped (type=%d)", (int)dropped_type);
}

/**
 * @brief   Clears the locked peer IP context.
 */
static void fsm_actions_reset_peer_ip_lock()
{
    peer_ip_locked = false;
    peer_ip        = (coap_ipv4_t){0};
}

void fsm_actions_loop_update()
{
    if (outgoing_started_at_ms != 0)
    {
        if ((esp_timer_get_time() / 1000 - outgoing_started_at_ms) >=
            OUTGOING_TIMEOUT_MS)
        {
            outgoing_started_at_ms = 0;
            APP_LOGW("Outgoing call timed out: No response from peer");
            fsm_event_t evt = {.sig = HOST_REJECT_SIG, .from_local = true};
            fsm_dispatch(&evt);
        }
    }

    if (fsm_get_state() == FSM_STATE_NOTIFY)
    {
        int notify_status = call_runtime_notify_loop_update();

        /* AUDIO_PLAYBACK_ERROR already dispatches NON_RECOVERABLE_SIG inside
         * call_runtime_notify_loop_update() - only EOF (normal completion)
         * needs handling here. */
        if (notify_status == AUDIO_PLAYBACK_EOF)
        {
            fsm_event_t evt = {.sig = NOTIFY_FINISHED_SIG, .from_local = true};
            fsm_dispatch(&evt);
        }
    }
}
