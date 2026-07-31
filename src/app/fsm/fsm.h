/** @file fsm.h
 *
 * @brief FSM implementation based on function pointers.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#ifndef __FSM_H__
#define __FSM_H__

#include <stdbool.h>

#ifdef __cplusplus
extern "C"
{
#endif

    /* ###### Global defines and switches ###### */

    /* ###### Global variables and structs ###### */
    /**
     * @brief Signals to dispatch. Will be embedded in an event struct.
     */
    typedef enum
    {
        INIT_SIG = 0, ///<    Signal for init state
        ENTRY_SIG,    ///<    Signal for entering a state
        EXIT_SIG,     ///<    Signal for exiting a state
        // System init done
        INIT_DONE_SIG, ///<    Signal for completed system init process
        // Incoming calls
        PEER_REQUEST_SIG, ///<    Signal for peer device is requesting a call
        HOST_ACCEPT_SIG,  ///<    Signal for requested incoming call accepted
        HOST_REJECT_SIG,  ///<    Signal for requested incoming call rejected
        // Outgoing calls
        HOST_REQUEST_SIG, ///<    Signal for this device is requesting a call
        PEER_ACCEPT_SIG,  ///<    Signal for outgoing call accepted by peer
                          ///<    device
        PEER_REJECT_SIG,  ///<    Signal for outgoing call rejected by peer
                          ///<    device
        // Reconnect / Connect
        CONN_NO_CONN_SIG,     ///<    Signal for connection loss
        CONN_ESTABLISHED_SIG, ///<    Signal for connection established to WiFi
                              ///<    and CoAP services
        // Non-recoverable error
        NON_RECOVERABLE_SIG, ///<    Signal for transitioning to non-recoverable
                             ///<    error state
        // Notify
        HOST_NOTIFY_SIG,     ///<    Signal for this device is notifying
        PEER_NOTIFY_SIG,     ///<    Signal for peer device is notifying
        NOTIFY_FINISHED_SIG, ///<    Signal for notification finished
        // Firmware update
        FW_UPDATE_DONE_SIG, ///<    Signal for fw update check/apply finished
                            ///<    (no-op or handled failure), proceed to
                            ///<    connect

    } fsm_signal_t;

    /**
     * @brief Different types of states.
     */
    typedef enum
    {
        TRAN_STATE,    ///<    Indicating a transition
        HANDLED_STATE, ///<    Indicating an entry or exit event
        IGNORED_STATE, ///<    Indicating an ignored event
        INIT_STATE     ///<    Indicating the initial state

    } fsm_state_t;

    /**
     * @brief Different identifiers for the states.
     *        Can be used to check which state the FSM is currently in.
     */
    typedef enum
    {
        FSM_STATE_BOOT, ///<    Early boot state (Serial + logging only), not
                        ///<    relevant for user operation
        FSM_STATE_FW_UPDATE, ///<    Checking/applying SD-card firmware update,
                             ///<    before the rest of system init
        FSM_STATE_INIT, ///<    Rest of system init (LED, buttons, credential
                        ///<    storage, audio/SD, network), after the
                        ///<    fw-update check
        FSM_STATE_CONNECT,   ///<    Connecting to network services (both after
                             ///<    init or connection loss)
        FSM_STATE_READY,     ///<    Ready for operation, waiting for user
                             ///<    interaction
        FSM_STATE_INCOMING,  ///<    Incoming call
        FSM_STATE_DURING_CALL,     ///<    In a call
        FSM_STATE_OUTGOING,        ///<    Requesting a call
        FSM_STATE_NON_RECOVERABLE, ///<    Non-recoverable error state, system
                                   ///<    must reboot
        FSM_STATE_NOTIFY, ///<    Notify state, triggered by user input or

    } fsm_state_id_t;

    /**
     * @brief Events to dispatch.
     */
    typedef struct
    {
        fsm_signal_t sig;        ///< Event signal
        bool         from_local; ///< Source of the event: Local or remote.

    } fsm_event_t;

    /**
     * @brief Function prototype for all state functions.
     */
    typedef fsm_state_t (*state_handler)(fsm_event_t const * const e);

    /**
     * @brief Callbacks for the FSM to call when a certain event happens.
     *        The callback function will be provided by the modules on higher
     * levels.
     */
    typedef struct
    {
        void (*on_boot_entry)(void);
        void (*on_fw_update_entry)(void);
        void (*on_fw_update_to_init)(void);
        void (*on_init_entry)(void);
        void (*on_init_to_connect)(void);
        void (*on_incoming_entry)(void);
        void (*on_incoming_exit)(void);
        void (*on_incoming_to_ready)(bool);
        void (*on_incoming_to_duringcall)(void);
        void (*on_outgoing_entry)(void);
        void (*on_outgoing_exit)(void);
        void (*on_outgoing_to_ready)(bool);
        void (*on_outgoing_to_duringcall)();
        void (*on_duringcall_entry)();
        void (*on_duringcall_exit)();
        void (*on_duringcall_to_ready)(bool);
        void (*on_connect_entry)(void);
        void (*on_connect_exit)(void);
        void (*on_connect_to_ready)(bool);
        void (*on_non_recoverable_entry)(void);
        void (*on_notify_entry)(void);
        void (*on_notify_exit)(void);

    } fsm_callbacks_t;

    /* ###### Header functions ###### */
    /**
     * @brief   Initialize the FSM and call initial state function.
     *
     * @return  void
     */
    void fsm_init();

    /**
     * @brief   Dispatch FSM events. Call this function for every incoming
     * event.
     *
     * @param[in]   e   Event to dispatch.
     *
     * @return  void
     */
    void fsm_dispatch(fsm_event_t const * const e);

    /**
     * @brief Register callback functions for FSM actions. Call this once during
     * system initialization.
     *
     * @return  void
     */
    void fsm_register_callbacks(const fsm_callbacks_t* cb);

    /**
     * @brief Returns the current state as defined in struct fsm_state_id_t.
     *
     * @return  Current state
     */
    fsm_state_id_t fsm_get_state();

#ifdef __cplusplus
}
#endif

#endif /* __FSM_H__ */
