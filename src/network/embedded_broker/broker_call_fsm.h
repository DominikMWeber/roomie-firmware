/** @file broker_call_fsm.h
 *
 * @brief Call signaling FSM for the embedded MQTT broker.
 *        Port of the StateMachine / ReadyState / CallingState / DuringCallState
 *        classes in roomie_mqtt_handler.py.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#ifndef __BROKER_CALL_FSM_H__
#define __BROKER_CALL_FSM_H__

#ifdef __cplusplus
extern "C"
{
#endif

/* Timeout in CALLING state before a broker/timeout is published (ms). */
#define BROKER_CALL_TIMEOUT_MS 30000U

    /**
     * @brief Callback used by the FSM to publish a broker response topic.
     *
     * @param[in] topic  Full MQTT topic string. Payload is always empty.
     */
    typedef void (*broker_call_publish_fn_t)(const char* topic);

    /**
     * @brief Inbound device event types parsed from intercom/dev/<event>/<ip>.
     */
    typedef enum
    {
        BROKER_EVT_CALLING,
        BROKER_EVT_ACCEPT,
        BROKER_EVT_REJECT,
        BROKER_EVT_TALK_REQUEST,
        BROKER_EVT_TALK_RELEASE,

    } broker_call_evt_t;

    /**
     * @brief Initialize the call FSM. Sets state to READY.
     *
     * @param[in] publish_fn  Callback for publishing broker MQTT topics.
     */
    void broker_call_fsm_init(broker_call_publish_fn_t publish_fn);

    /**
     * @brief Dispatch an inbound device event to the FSM.
     *
     * @param[in] evt        Event type parsed from the device's MQTT topic.
     * @param[in] source_ip  IP address extracted from the device's MQTT topic.
     */
    void broker_call_fsm_dispatch(broker_call_evt_t evt, const char* source_ip);

    /**
     * @brief Tick function for timeout detection. Call from main loop.
     */
    void broker_call_fsm_tick(void);

#ifdef __cplusplus
}
#endif

#endif /* __BROKER_CALL_FSM_H__ */
