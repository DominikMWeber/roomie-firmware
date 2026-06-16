/* ###### Includes ###### */
#include "fsm_actions.h"
//
#define APP_LOG_TAG "app.fsm.actions"
#include "logging/app_log.h"
//
#include "fsm.h"
#include "error_handling/error_handling.h"
#include "app/call_runtime/call_runtime.h"
#include "app/user_feedback/user_feedback.h"
#include "network/broker_comm/broker_comm.h"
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
static void fsm_handle_connect_to_ready(bool);
static void fsm_handle_non_recoverable_entry();

/* Callback functions linked to external modules. */
static void fsm_handle_conn_manager_on_connected();
static void fsm_handle_conn_manager_on_disconnected();
static void fsm_handle_user_input_on_positive_pressed();
static void fsm_handle_user_input_on_positive_released();
static void fsm_handle_user_input_on_negative();
static void fsm_handle_user_input_on_negative_long();
static void fsm_handle_broker_on_event(const broker_comm_event_t *event);
static void fsm_handle_broker_on_event_dropped(broker_comm_event_type_t dropped_type);
static void fsm_reset_broker_peer_ip_lock();

/* ###### Private variables ###### */
extern void system_init(); // in main.cpp

/* Source of truth for current call peer identity within app/FSM context. */
static bool broker_peer_ip_locked = false;
static IPAddress broker_peer_ip;
static bool startup_tone_requested = false;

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
        .on_connect_to_ready = fsm_handle_connect_to_ready,
        .on_non_recoverable_entry = fsm_handle_non_recoverable_entry,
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

static broker_comm_callbacks_t broker_comm_callbacks =
    {
        .on_event = fsm_handle_broker_on_event,
        .on_event_dropped = fsm_handle_broker_on_event_dropped,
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

    /* Register broker communication callbacks. */
    broker_comm_register_callbacks(&broker_comm_callbacks);
}

/* ###### Private functions implementation ###### */
/**
 * @brief   Entry handler for incoming-call FSM state.
 *
 * Updates user feedback to indicate an incoming call.
 */
static void fsm_handle_incoming_entry()
{
    APP_LOGI("Entering state: [Incoming]");

    user_feedback_set_state(USER_FEEDBACK_INCOMING_CALL);
}

/**
 * @brief   Exit handler for incoming-call FSM state.
 *
 * Resets visual feedback and looped tone playback state.
 */
static void fsm_handle_incoming_exit()
{
    APP_LOGI("Exiting state: [Incoming]");

    user_feedback_set_state(USER_FEEDBACK_OFF);
    call_runtime_reset_loop_tones();
}

/**
 * @brief   Transition action from incoming-call state to ready state.
 *
 * Plays reject tone, optionally notifies broker when action is local,
 * and clears locked peer IP context.
 *
 * @param[in]   from_local  True when transition was triggered locally.
 */
static void fsm_handle_incoming_to_ready(bool from_local)
{
    APP_LOGI("Transition: [Incoming] -> [Ready]");

    call_runtime_request_one_shot_tone(AUDIO_PLAYBACK_REJECT);

    /* Send MQTT notification for rejecting to server */
    if (from_local == true)
    {
        broker_comm_publish(BROKER_COMM_TX_REJECT);
    }

    /* Reset locked peer IP when call request is dismissed. */
    fsm_reset_broker_peer_ip_lock();
}

/**
 * @brief   Transition action from incoming-call state to during-call state.
 *
 * Notifies broker that the incoming call was accepted.
 */
static void fsm_handle_incoming_to_duringcall()
{
    APP_LOGI("Transition: [Incoming] -> [During Call]");

    // TODO: (Optional) Play start of call sound here

    broker_comm_publish(BROKER_COMM_TX_ACCEPT);
}

/**
 * @brief   Entry handler for outgoing-call FSM state.
 *
 * Publishes outgoing-call request and updates visual feedback.
 */
static void fsm_handle_outgoing_entry()
{
    APP_LOGI("Entering state: [Outgoing]");

    /* Send MQTT notification for outgoing call to server */
    broker_comm_publish(BROKER_COMM_TX_CALLING);

    user_feedback_set_state(USER_FEEDBACK_OUTGOING_CALL);
}

/**
 * @brief   Exit handler for outgoing-call FSM state.
 *
 * Resets visual feedback and looped tone playback state.
 */
static void fsm_handle_outgoing_exit()
{
    APP_LOGI("Exiting state: [Outgoing]");

    user_feedback_set_state(USER_FEEDBACK_OFF);
    call_runtime_reset_loop_tones();
}

/**
 * @brief   Transition action from outgoing-call state to ready state.
 *
 * Plays reject tone, optionally notifies broker when action is local,
 * and clears locked peer IP context.
 *
 * @param[in]   from_local  True when transition was triggered locally.
 */
static void fsm_handle_outgoing_to_ready(bool from_local)
{
    APP_LOGI("Transition: [Outgoing] -> [Ready]");

    call_runtime_request_one_shot_tone(AUDIO_PLAYBACK_REJECT);

    /* Send MQTT notification for rejecting to server */
    if (from_local == true)
    {
        broker_comm_publish(BROKER_COMM_TX_REJECT);
    }

    /* Reset locked peer IP when outgoing attempt is cancelled/rejected. */
    fsm_reset_broker_peer_ip_lock();
}

/**
 * @brief   Transition action from outgoing-call state to during-call state.
 */
static void fsm_handle_outgoing_to_duringcall()
{
    APP_LOGI("Transition: [Outgoing] -> [During Call]");

    /* No MQTT notification needed here. */
}

/**
 * @brief   Entry handler for during-call FSM state.
 *
 * Prepares audio buffers, applies locked peer context, updates user feedback,
 * and resets call role to receiver.
 */
static void fsm_handle_duringcall_entry()
{
    APP_LOGI("Entering state: [During Call]");

    /* Clear residual audio data from input buffers. */
    call_runtime_clear_audio_buffers();

    /* Keep call runtime bound to the locked peer IP for this call. */
    if (broker_peer_ip_locked == true)
    {
        call_runtime_set_remote_ip((uint32_t)broker_peer_ip);
    }

    /* Set LED indication to 'During Call. */
    user_feedback_set_state(USER_FEEDBACK_DURING_CALL);

    /* Reset role to "Receiver". */
    call_runtime_set_role_receiver();
}

/**
 * @brief   Exit handler for during-call FSM state.
 *
 * Clears audio buffers, resets visual feedback, and restores receiver role.
 */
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

/**
 * @brief   Transition action from during-call state to ready state.
 *
 * Plays reject tone, optionally notifies broker when action is local,
 * and clears locked peer IP context.
 *
 * @param[in]   from_local  True when transition was triggered locally.
 */
static void fsm_handle_duringcall_to_ready(bool from_local)
{
    APP_LOGI("Transition: [During Call] -> [Ready]");

    call_runtime_request_one_shot_tone(AUDIO_PLAYBACK_REJECT);

    /* Send MQTT notification for rejecting to server */
    if (from_local == true)
    {
        broker_comm_publish(BROKER_COMM_TX_REJECT);
    }

    /* Reset locked peer IP when leaving active call state. */
    fsm_reset_broker_peer_ip_lock();
}

/**
 * @brief   Entry handler for connect FSM state.
 *
 * Sets connecting feedback, resets connection manager, and clears peer lock.
 */
static void fsm_handle_connect_entry()
{
    APP_LOGI("Entering state: [Connect]");

    /* Set LED indication to 'Connecting'. */
    user_feedback_set_state(USER_FEEDBACK_CONNECTING);

    /* Reset connection state machine to start from WiFi */
    conn_manager_reset();

    /* Reset locked peer IP when entering reconnect flow. */
    fsm_reset_broker_peer_ip_lock();
}

/**
 * @brief   Exit handler for connect FSM state.
 *
 * Resets visual feedback state.
 */
static void fsm_handle_connect_exit()
{
    APP_LOGI("Exiting state: [Connect]");

    /* Reset LED indication. */
    user_feedback_set_state(USER_FEEDBACK_OFF);
}

/**
 * @brief   Transition action from connect state to ready state.
 *
 * Triggers one-time startup tone on the first successful transition.
 *
 * @param[in]   from_local  Transition source flag (unused).
 */
static void fsm_handle_connect_to_ready(bool from_local)
{
    (void)from_local;

    if (startup_tone_requested == false)
    {
        startup_tone_requested = true;
        call_runtime_request_one_shot_tone(AUDIO_PLAYBACK_STARTUP);
    }
}

/**
 * @brief   Entry handler for non-recoverable FSM state.
 *
 * Applies non-recoverable visual feedback.
 */
static void fsm_handle_non_recoverable_entry()
{
    APP_LOGI("Entering state: [Non-Recoverable]");

    /* Set LED indication to 'Non-Recoverable Error State'. */
    user_feedback_set_state(USER_FEEDBACK_NON_RECOVERABLE);

    // TODO: Set all output pins to defined state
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
        if (broker_comm_publish(BROKER_COMM_TX_REQUEST_SENDER_ROLE) != BROKER_COMM_OK)
        {
            /* Publishing failed. */
            APP_LOGE("Publishing broker message \"Request Sender Role\" failed.");

            // TODO_ERROR: push *soft* error to error handling queue
        }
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
        if (broker_comm_publish(BROKER_COMM_TX_RELEASE_SENDER_ROLE) != BROKER_COMM_OK)
        {
            /* Publishing failed. */
            APP_LOGE("Publishing broker message \"Release Sender Role\" failed.");

            // TODO_ERROR: *soft* error to error handling module queue
        }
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

    if (fsm_state == FSM_STATE_READY || fsm_state == FSM_STATE_CONNECT || fsm_state == FSM_STATE_NON_RECOVERABLE)
    {
        system_factory_reset();
    }
    // else: nothing to do.
}

/**
 * @brief   Broker communication callback: incoming broker event.
 *
 * Applies peer IP locking to keep call context bound to a single remote peer,
 * maps broker events to FSM signals, and forwards role assignment events to
 * call runtime.
 *
 * @param[in]   event   Pointer to broker event payload.
 */
static void fsm_handle_broker_on_event(const broker_comm_event_t *event)
{
    if (event == NULL)
    {
        return;
    }

    if (event->has_remote_ip == true)
    {
        if (broker_peer_ip_locked == false)
        {
            broker_peer_ip = event->remote_ip;
            broker_peer_ip_locked = true;
            call_runtime_set_remote_ip((uint32_t)event->remote_ip);
        }
        else if (event->remote_ip != broker_peer_ip)
        {
            APP_LOGW("Ignoring broker event from foreign peer IP during call context");
            return;
        }
    }

    fsm_event_t evt = {.sig = INIT_SIG, .from_local = false};
    bool should_dispatch_fsm_event = false;

    switch (event->type)
    {
    case BROKER_COMM_EVT_PEER_REQUEST:
    {
        evt.sig = PEER_REQUEST_SIG;
        should_dispatch_fsm_event = true;
        break;
    }
    case BROKER_COMM_EVT_PEER_ACCEPT:
    {
        evt.sig = PEER_ACCEPT_SIG;
        should_dispatch_fsm_event = true;
        break;
    }

    case BROKER_COMM_EVT_PEER_REJECT:
    {
        evt.sig = PEER_REJECT_SIG;
        should_dispatch_fsm_event = true;
        break;
    }

    case BROKER_COMM_EVT_SERVER_TIMEOUT:
    {
        evt.sig = SERVER_TIMEOUT;
        should_dispatch_fsm_event = true;
        break;
    }

    case BROKER_COMM_EVT_ROLE_SET_SENDER:
    {
        call_runtime_set_role_sender();
        break;
    }

    case BROKER_COMM_EVT_ROLE_SET_RECEIVER:
    {
        call_runtime_set_role_receiver();
        break;
    }

    default:
    {
        return;
    }
    }

    if (should_dispatch_fsm_event == true)
    {
        fsm_dispatch(&evt);
    }
}

/**
 * @brief   Broker communication callback: dropped broker event.
 *
 * Logs dropped event type for diagnostics.
 *
 * @param[in]   dropped_type  Type of broker event that was dropped.
 */
static void fsm_handle_broker_on_event_dropped(broker_comm_event_type_t dropped_type)
{
    APP_LOGW("Broker event dropped (type=%d)", static_cast<int>(dropped_type));
}

/**
 * @brief   Clears locked broker peer IP context.
 */
static void fsm_reset_broker_peer_ip_lock()
{
    broker_peer_ip_locked = false;
    broker_peer_ip = IPAddress();
}