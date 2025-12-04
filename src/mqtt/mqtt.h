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
#include <stdbool.h>

#ifdef __cplusplus
extern "C"
{
#endif

    /* ###### Global defines and switches ###### */

    /* ###### Global variables and structs ###### */

    /* ###### Header functions ###### */
    /**
     * @brief   Initialize MQTT communication on this device and register static MQTT callback function.
     *
     * @return  void
     */
    void mqtt_init_network();

    // TODO: Update docstring
    /**
     * @brief   Establish MQTT connection to server. Can be used for initial connection also.
     *
     *          NOTE: This function makes a single connection attempt.
     *
     * @return  bool: True if connection attempt was successfull, else false.
     */
    bool mqtt_connect();

    /**
     * @brief   Publish MQTT message for 'calling'.
     *
     * @return  void
     */
    void mqtt_publish_calling();

    /**
     * @brief   Publish MQTT message for 'reject'.
     *
     * @return  void
     */
    void mqtt_publish_reject();

    /**
     * @brief   Publish MQTT message for 'accept'.
     *
     * @return  void
     */
    void mqtt_publish_accept();

    /**
     * @brief   Publish MQTT message for 'voice_activity_start'.
     *
     * @return  void
     */
    void mqtt_publish_voice_activity_start();

    /**
     * @brief   Publish MQTT message for 'voice_activity_stop'.
     *
     * @return  void
     */
    void mqtt_publish_voice_activity_stop();

    /**
     * @brief   Dispatch MQTT messages. Must be called after a message is published.
     *
     * @return  void
     */
    void mqtt_dispatch();

    /**
     * @brief   Returns whether this device is connected to a MQTT server or not.
     *
     * @return  bool
     */
    bool mqtt_is_connected();

    /**
     * @brief   Poll pending incoming MQTT events. If events are pending, this function dispatches the FSM to process the events.
     *
     * @return  void
     */
    void mqtt_poll_fsm_events();

    /**
     * @brief   Retreive last known IP address of the remote device.
     *
     * @return  IP address of remote device
     */
    IPAddress mqtt_get_last_remote_ip();

#ifdef __cplusplus
}
#endif

#endif /* __MQTT_H__ */
