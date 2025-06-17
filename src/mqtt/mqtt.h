/** @file mqtt.h
 *
 * @brief Implements MQTT communication with the MQTT broker.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#ifndef __MQTT_H__
#define __MQTT_H__

#include <Arduino.h>

#ifdef __cplusplus
extern "C"
{
#endif

    /* ###### Global defines and switches ###### */
    typedef void (*mqtt_callback_t)(char *topic, byte *message, unsigned int length);

    /* ###### Global variables and structs ###### */

    /* ###### Header functions ###### */
    // TODO: write documentation
    void mqtt_init();

    void mqtt_reconnect();

    void mqtt_publish_calling();

    void mqtt_publish_reject();

    void mqtt_publish_accept();

    void mqtt_dispatch();

    bool mqtt_is_connected();

    void mqtt_poll_fsm_events();

    IPAddress mqtt_get_last_remote_ip();

#ifdef __cplusplus
}
#endif

#endif /* __MQTT_H__ */
