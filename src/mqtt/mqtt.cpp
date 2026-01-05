/* ###### Includes ###### */
#include "mqtt.h"
#include <Arduino.h>
#include <WiFi.h> // TODO: WiFi should not appear here
#include <PubSubClient.h>
#include <stdbool.h>
// Logging includes
#define APP_LOG_TAG "app.mqtt"
#include "logging/app_log.h"
// Application includes
#include "call_session/call_session.h" // For setting the role (sender / receiver) of the device
#include "fsm/fsm.h"                   // For dispatching events received via MQTT to the FSM
#include "credentials.h"

/* ###### Private defines ###### */

// TODO: ++ Refactor MQTT messages to topic + payload -> IP address should be payload, not included in topic!!!

/* ###### Private functions ###### */
static void mqtt_callback(char *topic, byte *message, unsigned int length);

/* ###### Private variables ###### */
static WiFiClient wifi_client;
static PubSubClient mqtt_client(wifi_client);

static volatile bool mqtt_event_pending = false;
static fsm_event_t mqtt_pending_event;

static IPAddress local_ip;  // This intercom device.
static IPAddress remote_ip; // Remote intercom device.
static char local_ip_char[16];

static String local_id; // Unique identifier string of this device using MAC address.

static const char *mqtt_server = "192.168.178.81"; // IP of HA / MQTT broker, TODO: move to config file.
static const int mqtt_port = 1883;                 // TODO: +++ move to config file.

static const char *subscribe_topic = "intercom/broker/#"; // Subscribe to messages from broker only (not to own messages).

/* For publishing device messages */ // ++ TODO: Put these MQTT messages in a separate file
static const char *calling_topic = "intercom/dev/calling";
static const char *accept_topic = "intercom/dev/accept";
static const char *reject_topic = "intercom/dev/reject";
static const char *voice_activity_start_topic = "intercom/dev/talk_request";
static const char *voice_activity_stop_topic = "intercom/dev/talk_release";

/* For matching broker-published topics */
static const char *broker_calling_prefix = "intercom/broker/calling";
static const char *broker_accept_prefix = "intercom/broker/accept";
static const char *broker_reject_prefix = "intercom/broker/reject";
static const char *broker_role_sender_prefix = "intercom/broker/role_sender";
static const char *broker_role_receiver_prefix = "intercom/broker/role_receiver";
static const char *timeout_topic = "intercom/broker/timeout";

/* ###### Public function implementation ###### */
void mqtt_init_network()
{
    /* Setup MQTT communication. */
    mqtt_client.setServer(mqtt_server, mqtt_port);
    mqtt_client.setCallback(mqtt_callback);

    /* Receive local addresses which will be attached to the published MQTT messages and for registration. */
    local_ip = WiFi.localIP(); // TODO: WiFi should not appear here
    local_ip.toString().toCharArray(local_ip_char, 16);

    local_id = "esp32-intercom-" + String(WiFi.macAddress()); // Attach MAC address for unique identification when connecting to the MQTT server.
}

bool mqtt_connect()
{
    APP_LOGI("Attempting MQTT connection...");

    if (mqtt_client.connected())
    {
        return true;
    }

    if (mqtt_client.connect(local_id.c_str(), MQTT_USER, MQTT_PASSWORD))
    {
        APP_LOGI("MQTT connected");
        mqtt_client.subscribe(subscribe_topic); // TODO: Check error codes
        return true;
    }
    else
    {
        APP_LOGE("MQTT connection failed, try again...");
        return false;
    }
}

void mqtt_publish_calling()
{
    mqtt_client.publish(calling_topic, local_ip_char);
}

void mqtt_publish_reject()
{
    mqtt_client.publish(reject_topic, local_ip_char);
}

void mqtt_publish_accept()
{
    mqtt_client.publish(accept_topic, local_ip_char);
}

void mqtt_publish_request_sender_role()
{
    mqtt_client.publish(voice_activity_start_topic, local_ip_char);
}

void mqtt_publish_release_sender_role()
{
    mqtt_client.publish(voice_activity_stop_topic, local_ip_char);
}

void mqtt_dispatch()
{
    mqtt_client.loop();
}

bool mqtt_is_connected()
{
    return mqtt_client.connected();
}

void mqtt_poll_fsm_events()
{
    if (true == mqtt_event_pending)
    {
        mqtt_event_pending = false;
        fsm_dispatch(&mqtt_pending_event);
    }
}

IPAddress mqtt_get_last_remote_ip()
{
    return remote_ip;
}

/* ###### Private functions implementation ###### */
static void mqtt_callback(char *topic, byte *message, unsigned int length)
{
    /* If there's a previous event pending, skip the current one. */
    if (true == mqtt_event_pending)
    {
        return;
    }

    fsm_event_t event;
    IPAddress parsed_ip;

    /* Timeout by broker. */
    if (strcmp(topic, timeout_topic) == 0)
    {
        event.sig = SERVER_TIMEOUT;
        event.from_local = false;
        remote_ip = IPAddress();
        mqtt_pending_event = event;
        mqtt_event_pending = true;
        return;
    }

    /* Role assignment by broker (non-FSM messages). */
    if (strncmp(topic, broker_role_sender_prefix, strlen(broker_role_sender_prefix)) == 0 &&
        topic[strlen(broker_role_sender_prefix)] == '/')
    {
        const char *ip_part = topic + strlen(broker_role_sender_prefix) + 1;
        if (strcmp(ip_part, local_ip_char) == 0)
        {
            call_session_set_role_sender();
        }
        return;
    }

    if (strncmp(topic, broker_role_receiver_prefix, strlen(broker_role_receiver_prefix)) == 0 &&
        topic[strlen(broker_role_receiver_prefix)] == '/')
    {
        const char *ip_part = topic + strlen(broker_role_receiver_prefix) + 1;
        if (strcmp(ip_part, local_ip_char) == 0)
        {
            call_session_set_role_receiver();
        }
        return;
    }

    /* Parse FSM event messages. */
    const char *matched_prefix = nullptr;
    fsm_signal_t matched_signal;

    /* Peer requesting a call. */
    if (strncmp(topic, broker_calling_prefix, strlen(broker_calling_prefix)) == 0 &&
        topic[strlen(broker_calling_prefix)] == '/')
    {
        matched_prefix = broker_calling_prefix;
        matched_signal = PEER_REQUEST_SIG;
    }
    /* Peer accepting. */
    else if (strncmp(topic, broker_accept_prefix, strlen(broker_accept_prefix)) == 0 &&
             topic[strlen(broker_accept_prefix)] == '/')
    {
        matched_prefix = broker_accept_prefix;
        matched_signal = PEER_ACCEPT_SIG;
    }
    /* Peer rejecting. */
    else if (strncmp(topic, broker_reject_prefix, strlen(broker_reject_prefix)) == 0 &&
             topic[strlen(broker_reject_prefix)] == '/')
    {
        matched_prefix = broker_reject_prefix;
        matched_signal = PEER_REJECT_SIG;
    }
    else
    {
        /* Topic not recognized. */
        return;
    }

    const char *ip_part = topic + strlen(matched_prefix) + 1;

    if (false == parsed_ip.fromString(ip_part))
    {
        APP_LOGW("Invalid IP in MQTT topic");
        return;
    }

    /* Ignore messages from self. */
    if (strcmp(ip_part, local_ip_char) == 0)
    {
        return;
    }

    /* Save remote ip address. */
    remote_ip = parsed_ip;

    event.sig = matched_signal;
    event.from_local = false;

    mqtt_pending_event = event;
    mqtt_event_pending = true;
}
