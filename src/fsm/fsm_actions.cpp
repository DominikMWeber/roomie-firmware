/* ###### Includes ###### */
#include "fsm_actions.h"
//
#include <Arduino.h>
#include "main.h"
#include "fsm.h"
#include "mqtt/mqtt.h"
#include "call_session/call_session.h"
#include "call_session/call_session_led_control.h"
#include "conn_manager/conn_manager.h"

/* ###### Private defines ###### */

/* ###### Private functions ###### */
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
static void fsm_handle_conn_manager_on_connected();
static void fsm_handle_conn_manager_on_disconnected();

/* ###### Private variables ###### */
static fsm_callbacks_t fsm_callbacks =
    {
        .on_init = fsm_handle_init,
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
};

/* ###### Public function implementation ###### */
void fsm_actions_register_actions()
{
    fsm_register_callbacks(&fsm_callbacks);

    /* Register connection manager callbacks */
    conn_manager_register_on_connected(fsm_handle_conn_manager_on_connected);
    conn_manager_register_on_disconnected(fsm_handle_conn_manager_on_disconnected);
}

/* ###### Private functions implementation ###### */
static void fsm_handle_incoming_entry()
{
    Serial.println("Entering state: Incoming");

    call_session_led_set_incoming();
}

static void fsm_handle_incoming_exit()
{
    Serial.println("Exiting state: Incoming");

    call_session_led_set_off();
    call_session_reset_audio_files();
}

static void fsm_handle_incoming_to_ready(bool from_local)
{
    Serial.println("Transition: Incoming > Ready");

    /* Send MQTT notification for rejecting to server */
    if (true == from_local)
    {
        mqtt_publish_reject();
    }
}
static void fsm_handle_incoming_to_duringcall()
{
    Serial.println("Transition: Incoming > During Call");

    // TODO: (Optional) Play start of call sound here

    mqtt_publish_accept();
}

static void fsm_handle_outgoing_entry()
{
    Serial.println("Entering state: Outgoing");

    /* Send MQTT notification for outgoing call to server */
    mqtt_publish_calling();

    call_session_led_set_outgoing();
}

static void fsm_handle_outgoing_exit()
{
    Serial.println("Exiting state: Outgoing");

    call_session_led_set_off();
    call_session_reset_audio_files();
}

static void fsm_handle_outgoing_to_ready(bool from_local)
{
    Serial.println("Transition: Outgoing > Ready");

    /* Send MQTT notification for rejecting to server */
    if (true == from_local)
    {
        mqtt_publish_reject();
    }
}

static void fsm_handle_outgoing_to_duringcall()
{
    Serial.println("Transition: Outgoing > During Call");

    /* No MQTT notification needed here. */
}

static void fsm_handle_duringcall_entry()
{
    Serial.println("Entering state: During Call");

    /* Clear residual audio data from input buffers. */
    call_session_clear_audio_buffers();

    /* Retreive remote ip address from MQTT module. */
    call_session_set_remote_ip(mqtt_get_last_remote_ip());

    /* Set LED indication to 'During Call. */
    call_session_led_set_during_call();

    // TODO:     /* Reset role to "Receiver". */
}

static void fsm_handle_duringcall_exit()
{
    Serial.println("Exiting state: During Call");

    /* Clear residual audio data from input buffers. */
    call_session_clear_audio_buffers();

    /* Reset LED indication. */
    call_session_led_set_off();

    /* Reset role to "Receiver". */
    call_session_set_role_receiver();
}

static void fsm_handle_duringcall_to_ready(bool from_local)
{
    Serial.println("Transition: During Call > Ready ");

    /* Send MQTT notification for rejecting to server */
    if (true == from_local)
    {
        mqtt_publish_reject();
    }
}

static void fsm_handle_connect_entry()
{
    Serial.println("Entering state: Connect");

    /* Reset connection state machine to start from WiFi */
    conn_manager_reset();
}

/**
 * @brief   Connection manager callback: network connection established.
 *
 * Dispatches FSM event to transition to ready state when WiFi and MQTT
 * are successfully connected.
 */
static void fsm_handle_conn_manager_on_connected()
{
    Serial.println("[FSM_ACTIONS] Connection established callback received");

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
    Serial.println("[FSM_ACTIONS] Connection lost callback received");

    fsm_event_t evt = {.sig = CONN_NO_CONN_SIG, .from_local = true};
    fsm_dispatch(&evt);
}