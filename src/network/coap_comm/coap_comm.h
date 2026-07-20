/** @file coap_comm.h
 *
 * @brief CoAP-based peer-to-peer signaling for call negotiation.
 *
 * Replaces broker_comm. All signaling is sent as CoAP NON POST messages to
 * the CoAP all-nodes multicast group (224.0.1.187:5683). Devices filter out
 * their own messages by source IP.
 *
 * Resource:
 *   POST /call  — call negotiation (CALLING, ACCEPT, REJECT)
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#ifndef __COAP_COMM_H__
#define __COAP_COMM_H__

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

/* ###### Global defines and switches ###### */
#define COAP_COMM_OK    0
#define COAP_COMM_ERROR -1

    /* ###### Global variables and structs ###### */

    /**
     * @brief IPv4 address, MSB-first (e.g. 192.168.1.1 → bytes {192,168,1,1}).
     */
    typedef struct
    {
        uint8_t bytes[4];
    } coap_ipv4_t;

    /**
     * @brief Outgoing message types.
     */
    typedef enum
    {
        COAP_COMM_TX_CALLING, ///< Initiate a call
        COAP_COMM_TX_REJECT,  ///< Reject / cancel a call
        COAP_COMM_TX_ACCEPT,  ///< Accept an incoming call
        COAP_COMM_TX_NOTIFY,  ///< Send a notification

    } coap_comm_tx_type_t;

    /**
     * @brief Incoming event types delivered to the application via callbacks.
     */
    typedef enum
    {
        COAP_COMM_EVT_PEER_REQUEST, ///< Peer is requesting a call
        COAP_COMM_EVT_PEER_ACCEPT,  ///< Peer accepted our outgoing call
        COAP_COMM_EVT_PEER_REJECT,  ///< Peer rejected our outgoing call
        COAP_COMM_EVT_PEER_NOTIFY,  ///< Peer is sending a notification

    } coap_comm_event_type_t;

    /**
     * @brief Event payload delivered to the application callback.
     */
    typedef struct
    {
        coap_comm_event_type_t type;
        coap_ipv4_t            remote_ip;
        bool                   has_remote_ip;

    } coap_comm_event_t;

    /**
     * @brief Application callbacks registered with
     * coap_comm_register_callbacks().
     */
    typedef struct
    {
        void (*on_event)(const coap_comm_event_t* event);
        void (*on_event_dropped)(coap_comm_event_type_t dropped_type);

    } coap_comm_callbacks_t;

    /* ###### Header functions ###### */

    /**
     * @brief   Initialize CoAP comm module.
     *
     * Caches the local IP address for self-filtering of multicast messages.
     * Call after WiFi is connected.
     *
     * @return  void
     */
    void coap_comm_init(void);

    /**
     * @brief   Open the CoAP multicast socket.
     *
     * Safe to call again after a WiFi reconnect — closes and reopens the
     * socket.
     *
     * @return  true on success, false on failure
     */
    bool coap_comm_connect(void);

    /**
     * @brief   Send a CoAP signaling message to the multicast group.
     *
     * @param[in]   type    Message type to publish.
     *
     * @return  COAP_COMM_OK on success, COAP_COMM_ERROR on failure
     */
    int coap_comm_publish(coap_comm_tx_type_t type);

    /**
     * @brief   Poll for incoming CoAP messages and dispatch pending events.
     *
     * Must be called periodically from the main loop.
     *
     * @return  void
     */
    void coap_comm_loop_update(void);

    /**
     * @brief   Returns true if the CoAP socket is open and ready.
     *
     * @return  bool
     */
    bool coap_comm_is_connected(void);

    /**
     * @brief   Register application callbacks. Call once during initialization.
     *
     * @param[in]   cb  Pointer to callback struct.
     *
     * @return  void
     */
    void coap_comm_register_callbacks(const coap_comm_callbacks_t* cb);

#ifdef __cplusplus
}
#endif

#endif /* __COAP_COMM_H__ */
