/* ###### Includes ###### */
#include "mqtt.h"
#include <Arduino.h>
#include <PubSubClient.h>
#include <stdbool.h>

#define APP_LOG_TAG "app.mqtt"
#include "logging/app_log.h"
#include "credentials.h"
#include "mqtt_topics.h"
#include "app/call_session/call_session.h" // TODO: use callbacks instead -> dependency inversion
#include "app/fsm/fsm.h"                   // TODO: use callbacks instead -> dependency inversion
#include "network/wifi_manager/wifi_manager.h"
#include "platform/credential_storage/credential_storage.h"

/* ###### Private defines ###### */

/* ###### Private functions ###### */
static void mqtt_callback(char *topic, byte *message, unsigned int length);

/* ###### Private variables ###### */
static WiFiClient wifi_client; // TODO: Put this to wifi manager
static PubSubClient mqtt_client(wifi_client);

static volatile bool mqtt_event_pending = false;
static fsm_event_t mqtt_pending_event;

typedef enum
{
    MQTT_ROLE_ACTION_NONE = 0,
    MQTT_ROLE_ACTION_SET_SENDER,
    MQTT_ROLE_ACTION_SET_RECEIVER,

} mqtt_role_action_t;

static volatile bool mqtt_role_action_pending = false;
static mqtt_role_action_t mqtt_pending_role_action = MQTT_ROLE_ACTION_NONE;

static IPAddress local_ip;
static IPAddress remote_ip;
static char local_ip_char[16];

static String local_id; // Unique identifier string of this device using MAC address.

static char mqtt_server[64]; // MQTT broker server address (loaded from Home Assistant IP)

/* ###### Public function implementation ###### */
void mqtt_init_network()
{
    /* Load MQTT server IP from Home Assistant IP credential storage. */
    if (credential_storage_load_ha_ip(mqtt_server, sizeof(mqtt_server)) != CRED_STORAGE_OK)
    {
        APP_LOGW("Failed to load Home Assistant IP from storage");
        return;
    }

    /* Setup MQTT communication. */
    mqtt_client.setServer(mqtt_server, MQTT_PORT);
    mqtt_client.setCallback(mqtt_callback);

    /* Receive local addresses which will be attached to the published MQTT messages and for registration. */
    local_ip = wifi_get_local_ip();
    local_ip.toString().toCharArray(local_ip_char, 16);

    local_id = wifi_get_device_id();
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
        mqtt_client.subscribe(MQTT_SUBSCRIBE); // TODO: Check error codes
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
    mqtt_client.publish(MQTT_TOPIC_CALLING, local_ip_char);
}

void mqtt_publish_reject()
{
    mqtt_client.publish(MQTT_TOPIC_REJECT, local_ip_char);
}

void mqtt_publish_accept()
{
    mqtt_client.publish(MQTT_TOPIC_ACCEPT, local_ip_char);
}

void mqtt_publish_request_sender_role()
{
    mqtt_client.publish(MQTT_TOPIC_VOICE_START, local_ip_char);
}

void mqtt_publish_release_sender_role()
{
    mqtt_client.publish(MQTT_TOPIC_VOICE_STOP, local_ip_char);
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

    /*
     * Role assignment messages are received in the MQTT callback, but applying them
     * may touch audio/I2S/UDP and should not happen inside the network callback.
     */
    if (true == mqtt_role_action_pending)
    {
        mqtt_role_action_pending = false;

        if (MQTT_ROLE_ACTION_SET_SENDER == mqtt_pending_role_action)
        {
            mqtt_pending_role_action = MQTT_ROLE_ACTION_NONE;
            call_session_set_role_sender();
        }
        else if (MQTT_ROLE_ACTION_SET_RECEIVER == mqtt_pending_role_action)
        {
            mqtt_pending_role_action = MQTT_ROLE_ACTION_NONE;
            call_session_set_role_receiver();
        }
        else
        {
            mqtt_pending_role_action = MQTT_ROLE_ACTION_NONE;
        }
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
    if (strcmp(topic, MQTT_BROKER_TIMEOUT) == 0)
    {
        event.sig = SERVER_TIMEOUT;
        event.from_local = false;
        remote_ip = IPAddress();
        mqtt_pending_event = event;
        mqtt_event_pending = true;
        return;
    }

    /* Role assignment by broker (non-FSM messages). */
    if (strncmp(topic, MQTT_BROKER_ROLE_SENDER, strlen(MQTT_BROKER_ROLE_SENDER)) == 0 &&
        topic[strlen(MQTT_BROKER_ROLE_SENDER)] == '/')
    {
        const char *ip_part = topic + strlen(MQTT_BROKER_ROLE_SENDER) + 1;
        if (strcmp(ip_part, local_ip_char) == 0)
        {
            if (false == mqtt_role_action_pending)
            {
                mqtt_pending_role_action = MQTT_ROLE_ACTION_SET_SENDER;
                mqtt_role_action_pending = true;
            }
        }
        return;
    }

    if (strncmp(topic, MQTT_BROKER_ROLE_RECEIVER, strlen(MQTT_BROKER_ROLE_RECEIVER)) == 0 &&
        topic[strlen(MQTT_BROKER_ROLE_RECEIVER)] == '/')
    {
        const char *ip_part = topic + strlen(MQTT_BROKER_ROLE_RECEIVER) + 1;
        if (strcmp(ip_part, local_ip_char) == 0)
        {
            if (false == mqtt_role_action_pending)
            {
                mqtt_pending_role_action = MQTT_ROLE_ACTION_SET_RECEIVER;
                mqtt_role_action_pending = true;
            }
        }
        return;
    }

    /* Parse FSM event messages. */
    const char *matched_prefix = nullptr;
    fsm_signal_t matched_signal;

    /* Peer requesting a call. */
    if (strncmp(topic, MQTT_BROKER_CALLING, strlen(MQTT_BROKER_CALLING)) == 0 &&
        topic[strlen(MQTT_BROKER_CALLING)] == '/')
    {
        matched_prefix = MQTT_BROKER_CALLING;
        matched_signal = PEER_REQUEST_SIG;
    }
    /* Peer accepting. */
    else if (strncmp(topic, MQTT_BROKER_ACCEPT, strlen(MQTT_BROKER_ACCEPT)) == 0 &&
             topic[strlen(MQTT_BROKER_ACCEPT)] == '/')
    {
        matched_prefix = MQTT_BROKER_ACCEPT;
        matched_signal = PEER_ACCEPT_SIG;
    }
    /* Peer rejecting. */
    else if (strncmp(topic, MQTT_BROKER_REJECT, strlen(MQTT_BROKER_REJECT)) == 0 &&
             topic[strlen(MQTT_BROKER_REJECT)] == '/')
    {
        matched_prefix = MQTT_BROKER_REJECT;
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
