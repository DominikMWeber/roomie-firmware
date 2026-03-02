/** @file broker_comm.h
 *
 * @brief Broker communication interface for MQTT signaling.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#ifndef __BROKER_COMM_H__
#define __BROKER_COMM_H__

#include <Arduino.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C"
{
#endif

    /* ###### Global defines and switches ###### */
#define BROKER_COMM_OK 0
#define BROKER_COMM_ERROR -1

    /* ###### Global variables and structs ###### */

    /**
     * @brief Types of incoming broker events.
     */
    typedef enum
    {
        BROKER_COMM_EVT_PEER_REQUEST = 0,
        BROKER_COMM_EVT_PEER_ACCEPT,
        BROKER_COMM_EVT_PEER_REJECT,
        BROKER_COMM_EVT_SERVER_TIMEOUT,
        BROKER_COMM_EVT_ROLE_SET_SENDER,
        BROKER_COMM_EVT_ROLE_SET_RECEIVER,

    } broker_comm_event_type_t;

    /**
     * @brief Incoming broker event payload.
     */
    typedef struct
    {
        broker_comm_event_type_t type;
        IPAddress remote_ip;
        bool has_remote_ip;

    } broker_comm_event_t;

    /**
     * @brief Callbacks for the broker communication module.
     *        Implemented by application-level code.
     */
    typedef struct
    {
        void (*on_event)(const broker_comm_event_t *event);
        void (*on_event_dropped)(broker_comm_event_type_t dropped_type);

    } broker_comm_callbacks_t;

    /**
     * @brief Types of outgoing publish messages.
     */
    typedef enum
    {
        BROKER_COMM_TX_CALLING = 0,
        BROKER_COMM_TX_REJECT,
        BROKER_COMM_TX_ACCEPT,
        BROKER_COMM_TX_REQUEST_SENDER_ROLE,
        BROKER_COMM_TX_RELEASE_SENDER_ROLE,

    } broker_comm_tx_type_t;

    /* ###### Header functions ###### */
    /**
     * @brief   Initialize broker communication.
     *
     * Loads broker configuration and sets up MQTT client callbacks.
     *
     * @return  void
     */
    void broker_comm_init();

    /**
     * @brief Register callback functions for broker events.
     *
     * @param[in]   cb  Pointer to callback struct containing event handlers.
     * @return  void
     */
    void broker_comm_register_callbacks(const broker_comm_callbacks_t *cb);

    /**
     * @brief   Attempt a single connection to the MQTT broker.
     *
     * @return  bool: True if connected, else false.
     */
    bool broker_comm_connect();

    /**
     * @brief   Service MQTT I/O and dispatch pending broker events.
     *
     * Call this function periodically from the main loop.
     *
     * @return  void
     */
    void broker_comm_loop_update();

    /**
     * @brief   Publish a broker message using the message type selector.
     *
     * @param[in]   type    Outgoing message type.
     * @return  bool: True if published successfully, else false.
     */
    int broker_comm_publish(broker_comm_tx_type_t type);

    /**
     * @brief   Returns whether this device is connected to a MQTT server or not.
     *
     * @return  bool
     */
    bool broker_comm_is_connected();

#ifdef __cplusplus
}
#endif

#endif /* __BROKER_COMM_H__ */
