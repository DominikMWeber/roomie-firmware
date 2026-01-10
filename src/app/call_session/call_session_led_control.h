#ifndef __CALL_SESSION_LED_CONTROL_H__
#define __CALL_SESSION_LED_CONTROL_H__

#ifdef __cplusplus
extern "C"
{
#endif

    void call_session_led_set_incoming();
    void call_session_led_set_outgoing();
    void call_session_led_set_during_call();
    void call_session_led_set_connecting();
    void call_session_led_set_off();

#ifdef __cplusplus
}
#endif

#endif /* __CALL_SESSION_LED_CONTROL_H__ */
