/** @file user_feedback.h
 *
 * @brief Application-level user feedback (LED, buzzer, etc.) output interface.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2026 Dominik Weber. All rights reserved.
 */

#ifndef __USER_FEEDBACK_H__
#define __USER_FEEDBACK_H__

#ifdef __cplusplus
extern "C"
{
#endif

/* ###### Global defines and switches ###### */
#define USER_FEEDBACK_OK    0
#define USER_FEEDBACK_ERROR -1

    /* ###### Global variables and structs ###### */

    /**
     * @brief User feedback state identifiers (LED patterns, etc.)
     */
    typedef enum
    {
        USER_FEEDBACK_OFF = 0,
        USER_FEEDBACK_CONNECTING,
        USER_FEEDBACK_INCOMING_CALL,
        USER_FEEDBACK_OUTGOING_CALL,
        USER_FEEDBACK_DURING_CALL,
        USER_FEEDBACK_NON_RECOVERABLE,
        USER_FEEDBACK_NOTIFY,

    } user_feedback_state_t;

    /**
     * @brief   Initializes user feedback hardware (LEDs, buzzers, etc.).
     *
     * @return  USER_FEEDBACK_OK on success, USER_FEEDBACK_ERROR on failure
     */
    int user_feedback_init();

    /**
     * @brief   Call periodically to update feedback output (e.g. LED
     * animation).
     *
     * @return  void
     */
    void user_feedback_loop_update();

    /**
     * @brief   Set the current feedback state (e.g. for call, connect, error,
     * etc.).
     *
     * @param[in] state  Feedback state identifier
     *
     * @return  USER_FEEDBACK_OK on success, USER_FEEDBACK_ERROR on failure
     */
    int user_feedback_set_state(user_feedback_state_t state);

#ifdef __cplusplus
}
#endif

#endif /* __USER_FEEDBACK_H__ */
