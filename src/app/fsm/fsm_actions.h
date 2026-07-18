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
    void fsm_actions_loop_update();

#ifdef __cplusplus
}
#endif

#endif /* __FSM_ACTIONS_H__ */
