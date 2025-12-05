#ifndef __MAIN_H__
#define __MAIN_H__

#ifdef __cplusplus
extern "C"
{
#endif

    /**
     * @brief Initialize hardware and peripherals.
     *        Called by FSM during INIT state.
     */
    void fsm_handle_init(void);

    /**
     * @brief Reset the connection state machine to start from WiFi.
     *        Called when entering the CONNECT state.
     */
    void reset_connect_step(void);

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H__ */