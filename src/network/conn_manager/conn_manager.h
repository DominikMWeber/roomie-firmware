/** @file conn_manager.h
 *
 * @brief Connection state management for WiFi, MQTT, and network modules.
 *
 * Manages the connection lifecycle including WiFi provisioning via captive portal,
 * WiFi connection, network module initialization, and MQTT connection.
 * Also provides a watchdog function to detect connection losses.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#ifndef __CONN_MANAGER_H__
#define __CONN_MANAGER_H__

#include <stdbool.h>

#ifdef __cplusplus
extern "C"
{
#endif

    /* ###### Global defines and switches ###### */
#define CONN_MANAGER_OK 0
#define CONN_MANAGER_ERROR -1

    /* ###### Global variables and structs ###### */

    /**
     * @brief Callbacks for the connection manager.
     *        The callback functions will be provided by FSM code.
     */
    typedef struct
    {
        void (*on_connected)(void);    ///< Callback for connection established
        void (*on_disconnected)(void); ///< Callback for connection lost
    } conn_manager_callbacks_t;

    /* ###### Header functions ###### */ /**
                                          * @brief   Initialize connection manager.
                                          *
                                          * Must be called once during system initialization to set up the connection
                                          * state machine and prepare for connection establishment.
                                          *
                                          * @return  CONN_MANAGER_OK on success, CONN_MANAGER_ERROR on failure
                                          */
    int conn_manager_init();

    /**
     * @brief   Main connection loop to be called from the application loop during FSM_STATE_CONNECT.
     *
     * Handles the connection sequence: provisioning -> WiFi -> module init -> MQTT.
     * This function is non-blocking and makes incremental progress through the
     * connection sequence on each call.
     *
     * @return  void
     */
    void conn_manager_loop_update();

    /**
     * @brief   Connection watchdog to detect and report connection losses.
     *
     * Must be called periodically from the application loop during connected states.
     * Monitors WiFi and MQTT connection status and dispatches FSM events when
     * connection loss is detected.
     *
     * @return  void
     */
    void conn_manager_watchdog_loop_update();

    /**
     * @brief   Reset connection state machine to initial provisioning state.
     *
     * Used when connection is lost or when system needs to re-establish connection
     * from the beginning. This will restart the captive portal if needed.
     *
     * @return  void
     */
    void conn_manager_reset();

    /**
     * @brief Register callback functions for connection events. Call this once during system initialization.
     *
     * @param[in]   cb  Pointer to callback struct containing all connection event handlers
     * @return  void
     */
    void conn_manager_register_callbacks(const conn_manager_callbacks_t *cb);

#ifdef __cplusplus
}
#endif

#endif /* __CONN_MANAGER_H__ */
