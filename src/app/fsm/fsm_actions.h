/** @file fsm_actions.h
 *
 * @brief Definitions for FSM transition functions.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#ifndef __FSM_ACTIONS_H__
#define __FSM_ACTIONS_H__

#ifdef __cplusplus
extern "C"
{
#endif

    /* ###### Global defines and switches ###### */

    /* ###### Global variables and structs ###### */

    /* ###### Header functions ###### */
    /**
     * @brief Register callback functions to the FSM.
     *
     * @return  void
     */
    void fsm_actions_register_actions();

    /**
     * @brief Periodic update. Call from main loop in all active states.
     *
     * Handles two key periodic operations:
     * 1. Rejects an unanswered outgoing call after OUTGOING_TIMEOUT_MS, which
     *    sends a CoAP REJECT so the peer also returns to ready state.
     * 2. Polls notify tone playback completion and dispatches
     * NOTIFY_FINISHED_SIG on EOF or playback error while in FSM_STATE_NOTIFY.
     *
     * @return  void
     */
    void fsm_actions_loop_update();

#ifdef __cplusplus
}
#endif

#endif /* __FSM_ACTIONS_H__ */
