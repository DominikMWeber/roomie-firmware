/** @file mqtt_topics.h
 *
 * @brief MQTT topic and broker configuration constants for Roomie firmware.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#ifndef MQTT_TOPICS_H
#define MQTT_TOPICS_H
// TODO: ++ Refactor MQTT messages to topic + payload -> IP address should be payload, not included in topic!!!

/* ###### MQTT Broker Configuration ###### */
#define MQTT_PORT 1883
#define MQTT_TOPIC_CALLING "intercom/dev/calling"
#define MQTT_TOPIC_ACCEPT "intercom/dev/accept"
#define MQTT_TOPIC_REJECT "intercom/dev/reject"
#define MQTT_TOPIC_VOICE_START "intercom/dev/talk_request"
#define MQTT_TOPIC_VOICE_STOP "intercom/dev/talk_release"

/* ###### Broker Subscribe Topics ###### */
#define MQTT_SUBSCRIBE "intercom/broker/#"

/* ###### Broker Publishing Topics (Subscribed) ###### */
#define MQTT_BROKER_CALLING "intercom/broker/calling"
#define MQTT_BROKER_ACCEPT "intercom/broker/accept"
#define MQTT_BROKER_REJECT "intercom/broker/reject"
#define MQTT_BROKER_ROLE_SENDER "intercom/broker/role_sender"
#define MQTT_BROKER_ROLE_RECEIVER "intercom/broker/role_receiver"
#define MQTT_BROKER_TIMEOUT "intercom/broker/timeout"

#endif // MQTT_TOPICS_H
