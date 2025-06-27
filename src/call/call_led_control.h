#ifndef __CALL_LED_CONTROL_H__
#define __CALL_LED_CONTROL_H__

#ifdef __cplusplus
extern "C"
{
#endif

    void call_led_control_set_incoming();
    void call_led_control_set_outgoing();
    void call_led_control_set_off();
    void call_led_control_set_during_call();

#ifdef __cplusplus
}
#endif

#endif /* __CALL_LED_CONTROL_H__ */
