/* ###### Includes ###### */
#include "fsm_actions.h"
//
#define APP_LOG_TAG "app.fsm.actions"
#include "logging/app_log.h"
//
#include "fsm.h"
#include "app/call_runtime/call_runtime.h"
#include "app/user_feedback/user_feedback.h"
#include "network/mqtt/mqtt.h"
#include "network/conn_manager/conn_manager.h"
#include "platform/user_input/user_input.h"

/* ###### Private defines ###### */

/* ###### Private functions ###### */

/* Internal transition functions. */
static void fsm_handle_incoming_entry();
static void fsm_handle_incoming_exit();
static void fsm_handle_incoming_to_ready(bool);
static void fsm_handle_incoming_to_duringcall();
static void fsm_handle_outgoing_entry();
static void fsm_handle_outgoing_exit();
static void fsm_handle_outgoing_to_ready(bool);
static void fsm_handle_outgoing_to_duringcall();
static void fsm_handle_duringcall_entry();
static void fsm_handle_duringcall_exit();
static void fsm_handle_duringcall_to_ready(bool);
static void fsm_handle_connect_entry();
static void fsm_handle_connect_exit();

/* Callback functions linked to external modules. */
static void fsm_handle_conn_manager_on_connected();
static void fsm_handle_conn_manager_on_disconnected();
static void fsm_handle_user_input_on_positive_pressed();
static void fsm_handle_user_input_on_positive_released();
static void fsm_handle_user_input_on_negative();
static void fsm_handle_user_input_on_negative_long();

/* ###### Private variables ###### */
extern void system_init(); // in main.cpp

static fsm_callbacks_t fsm_callbacks =
    {
        .on_init = system_init,
        .on_incoming_entry = fsm_handle_incoming_entry,
        .on_incoming_exit = fsm_handle_incoming_exit,
        .on_incoming_to_ready = fsm_handle_incoming_to_ready,
        .on_incoming_to_duringcall = fsm_handle_incoming_to_duringcall,
        .on_outgoing_entry = fsm_handle_outgoing_entry,
        .on_outgoing_exit = fsm_handle_outgoing_exit,
        .on_outgoing_to_ready = fsm_handle_outgoing_to_ready,
        .on_outgoing_to_duringcall = fsm_handle_outgoing_to_duringcall,
        .on_duringcall_entry = fsm_handle_duringcall_entry,
        .on_duringcall_exit = fsm_handle_duringcall_exit,
        .on_duringcall_to_ready = fsm_handle_duringcall_to_ready,
        .on_connect_entry = fsm_handle_connect_entry,
        .on_connect_exit = fsm_handle_connect_exit,
};

static user_input_callbacks_t user_input_callbacks =
    {
        .on_positive_pressed = fsm_handle_user_input_on_positive_pressed,
        .on_positive_released = fsm_handle_user_input_on_positive_released,
        .on_negative = fsm_handle_user_input_on_negative,
        .on_negative_long = fsm_handle_user_input_on_negative_long,
};

static conn_manager_callbacks_t conn_manager_callbacks =
    {
        .on_connected = fsm_handle_conn_manager_on_connected,
        .on_disconnected = fsm_handle_conn_manager_on_disconnected,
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
}

/* ###### Private functions implementation ###### */
static void fsm_handle_incoming_entry()
{
    APP_LOGI("Entering state: [Incoming]");

    user_feedback_set_state(USER_FEEDBACK_INCOMING_CALL);
}

static void fsm_handle_incoming_exit()
{
    APP_LOGI("Exiting state: [Incoming]");

    user_feedback_set_state(USER_FEEDBACK_OFF);
    call_runtime_reset_audio_playback();
}

static void fsm_handle_incoming_to_ready(bool from_local)
{
    APP_LOGI("Transition: [Incoming] -> [Ready]");

    /* Send MQTT notification for rejecting to server */
    if (from_local == true)
    {
        mqtt_publish_reject();
    }
}
static void fsm_handle_incoming_to_duringcall()
{
    APP_LOGI("Transition: [Incoming] -> [During Call]");

    // TODO: (Optional) Play start of call sound here

    mqtt_publish_accept();
}

static void fsm_handle_outgoing_entry()
{
    APP_LOGI("Entering state: [Outgoing]");

    /* Send MQTT notification for outgoing call to server */
    mqtt_publish_calling();

    user_feedback_set_state(USER_FEEDBACK_OUTGOING_CALL);
}

static void fsm_handle_outgoing_exit()
{
    APP_LOGI("Exiting state: [Outgoing]");

    user_feedback_set_state(USER_FEEDBACK_OFF);
    call_runtime_reset_audio_playback();
}

static void fsm_handle_outgoing_to_ready(bool from_local)
{
    APP_LOGI("Transition: [Outgoing] -> [Ready]");

    /* Send MQTT notification for rejecting to server */
    if (from_local == true)
    {
        mqtt_publish_reject();
    }
}

static void fsm_handle_outgoing_to_duringcall()
{
    APP_LOGI("Transition: [Outgoing] -> [During Call]");

    /* No MQTT notification needed here. */
}

static void fsm_handle_duringcall_entry()
{
    APP_LOGI("Entering state: [During Call]");

    /* Clear residual audio data from input buffers. */
    call_runtime_clear_audio_buffers();

    /* Retreive remote ip address from MQTT module. */
    call_runtime_set_remote_ip(mqtt_get_last_remote_ip());

    /* Set LED indication to 'During Call. */
    user_feedback_set_state(USER_FEEDBACK_DURING_CALL);

    /* Reset role to "Receiver". */
    call_runtime_set_role_receiver();
}

static void fsm_handle_duringcall_exit()
{
    APP_LOGI("Exiting state: [During Call]");

    /* Clear residual audio data from input buffers. */
    call_runtime_clear_audio_buffers();

    /* Reset LED indication. */
    user_feedback_set_state(USER_FEEDBACK_OFF);

    /* Reset role to "Receiver". */
    call_runtime_set_role_receiver();
}

static void fsm_handle_duringcall_to_ready(bool from_local)
{
    APP_LOGI("Transition: [During Call] -> [Ready]");

    /* Send MQTT notification for rejecting to server */
    if (from_local == true)
    {
        mqtt_publish_reject();
    }
}

static void fsm_handle_connect_entry()
{
    APP_LOGI("Entering state: [Connect]");

    /* Set LED indication to 'Connecting'. */
    user_feedback_set_state(USER_FEEDBACK_CONNECTING);

    /* Reset connection state machine to start from WiFi */
    conn_manager_reset();
}

static void fsm_handle_connect_exit()
{
    APP_LOGI("Exiting state: [Connect]");

    /* Reset LED indication. */
    user_feedback_set_state(USER_FEEDBACK_OFF);
}

/**
 * @brief   Connection manager callback: network connection established.
 *
 * Dispatches FSM event to transition to ready state when WiFi and MQTT
 * are successfully connected.
 */
static void fsm_handle_conn_manager_on_connected()
{
    APP_LOGI("\"Connection Established\" callback received");

    fsm_event_t evt = {.sig = CONN_ESTABLISHED_SIG, .from_local = true};
    fsm_dispatch(&evt);
}

/**
 * @brief   Connection manager callback: network connection lost.
 *
 * Dispatches FSM event to transition back to connect state when WiFi or MQTT
 * connection is lost.
 */
static void fsm_handle_conn_manager_on_disconnected()
{
    APP_LOGI("\"Connection Lost\" callback received");

    fsm_event_t evt = {.sig = CONN_NO_CONN_SIG, .from_local = true};
    fsm_dispatch(&evt);
}

/**
 * @brief   User input callback: User positive input event (pressed).
 *
 * Dispatches FSM event to accept an incoming call, to trigger an outgoing call or to activate push-to-talk.
 */
static void fsm_handle_user_input_on_positive_pressed()
{
    APP_LOGI("User positive input (pressed) callback received");

    fsm_event_t acc = {.sig = HOST_ACCEPT_SIG, .from_local = true};
    fsm_dispatch(&acc);

    fsm_event_t req = {.sig = HOST_REQUEST_SIG, .from_local = true};
    fsm_dispatch(&req);

    fsm_state_id_t fsm_state = fsm_get_state();

    if (fsm_state == FSM_STATE_DURING_CALL)
    {
        mqtt_publish_request_sender_role();
        mqtt_dispatch();
    }
}

/**
 * @brief   User input callback: User positive input event (released).
 *
 * Dispatches FSM event to deactive push-to-talk.
 */
static void fsm_handle_user_input_on_positive_released()
{
    APP_LOGI("User positive input (released) callback received");

    fsm_state_id_t fsm_state = fsm_get_state();

    if (fsm_state == FSM_STATE_DURING_CALL)
    {
        mqtt_publish_release_sender_role();
        mqtt_dispatch();
    }
}

/**
 * @brief   User input callback: User reject event.
 *
 * Dispatches FSM event to reject an incoming call or to cancel an active call.
 */
static void fsm_handle_user_input_on_negative()
{
    APP_LOGI("User negative input callback received");

    fsm_event_t evt = {.sig = HOST_REJECT_SIG, .from_local = true};
    fsm_dispatch(&evt);
}

/**
 * @brief   User input callback: Long user reject button press, used for factory reset.
 *
 * Executes factory reset.
 */
extern void system_factory_reset(); // in main.cpp

static void fsm_handle_user_input_on_negative_long()
{
    APP_LOGI("User long negative input callback received");

    fsm_state_id_t fsm_state = fsm_get_state();

    if (fsm_state == FSM_STATE_READY || fsm_state == FSM_STATE_CONNECT)
    {
        system_factory_reset();
    }
    else
    {
        // Nothing to do.
    }
}