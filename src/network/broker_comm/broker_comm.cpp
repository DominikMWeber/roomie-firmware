/* ###### Includes ###### */
#include "broker_comm.h"
#include <Arduino.h>
#include <PubSubClient.h>
#include <WiFi.h>
#include <stdbool.h>

#define APP_LOG_TAG "network.brokercomm"
#include "credentials.h"
#include "logging/app_log.h"
#include "mqtt_topics.h"
#include "network/embedded_broker/embedded_broker.h"
#include "network/wifi_manager/wifi_manager.h"
#include "platform/credential_storage/credential_storage.h"

/* ###### Private defines ###### */

/* ###### Private functions ###### */
static void mqtt_callback(char* topic, byte* message, unsigned int length);
static void mqtt_poll_events();
static void mqtt_enqueue_event(broker_comm_event_type_t type,
                               IPAddress remote_ip_value, bool has_remote_ip);

/* ###### Private variables ###### */
static const broker_comm_callbacks_t* callbacks = NULL;

static WiFiClient   wifi_client;
static PubSubClient mqtt_client(wifi_client);

static volatile bool       mqtt_event_pending = false;
static broker_comm_event_t mqtt_pending_event;

static IPAddress local_ip;
static char      local_ip_char[16];

static String
    local_id; // Unique identifier string of this device using MAC address.

static char mqtt_server[64]; // MQTT broker server address (loaded from Home
                             // Assistant IP)

/* ###### Public function implementation ###### */
void broker_comm_init()
{
    /* Load MQTT broker server IP: own WiFi IP when this device is the broker
     * (lwIP loopback 127.0.0.1 is not reachable on ESP32), stored IP otherwise.
     */
    if (embedded_broker_is_active())
    {
        wifi_get_local_ip().toString().toCharArray(mqtt_server,
                                                   sizeof(mqtt_server));
        APP_LOGI("Broker mode: connecting MQTT client to own IP %s:%d",
                 mqtt_server, MQTT_PORT);
    }
    else if (credential_storage_load_broker_ip(
                 mqtt_server, sizeof(mqtt_server)) != CRED_STORAGE_OK)
    {
        APP_LOGW("Failed to load broker IP from storage");
        return;
    }
    else
    {
        APP_LOGI("Client mode: connecting MQTT client to %s:%d", mqtt_server,
                 MQTT_PORT);
    }

    /* Setup MQTT communication. */
    mqtt_client.setServer(mqtt_server, MQTT_PORT);
    mqtt_client.setCallback(mqtt_callback);

    /* Receive local addresses which will be attached to the published MQTT
     * messages and for registration. */
    local_ip = wifi_get_local_ip();
    local_ip.toString().toCharArray(local_ip_char, 16);

    local_id = wifi_get_device_id();
}

bool broker_comm_connect()
{
    APP_LOGI("Attempting MQTT connection...");

    if (mqtt_client.connected() == true)
    {
        return true;
    }

    if (mqtt_client.connect(local_id.c_str(), MQTT_USER, MQTT_PASSWORD) == true)
    {
        APP_LOGI("MQTT connected");
        mqtt_client.subscribe(MQTT_SUBSCRIBE); // TODO: Check error codes
        return true;
    }
    else
    {
        APP_LOGE("MQTT connection failed (state=%d), try again...",
                 mqtt_client.state());
        return false;
    }
}

int broker_comm_publish(broker_comm_tx_type_t type)
{
    const char* topic = NULL;

    switch (type)
    {
    case BROKER_COMM_TX_CALLING:
    {
        topic = MQTT_TOPIC_CALLING;
        break;
    }

    case BROKER_COMM_TX_REJECT:
    {
        topic = MQTT_TOPIC_REJECT;
        break;
    }

    case BROKER_COMM_TX_ACCEPT:
    {
        topic = MQTT_TOPIC_ACCEPT;
        break;
    }

    case BROKER_COMM_TX_REQUEST_SENDER_ROLE:
    {
        topic = MQTT_TOPIC_VOICE_START;
        break;
    }

    case BROKER_COMM_TX_RELEASE_SENDER_ROLE:
    {
        topic = MQTT_TOPIC_VOICE_STOP;
        break;
    }

    default:
    {
        APP_LOGW("Invalid broker publish type");
        return BROKER_COMM_ERROR;
    }
    }

    if (mqtt_client.publish(topic, local_ip_char) == false)
    {
        return BROKER_COMM_ERROR;
    }

    return BROKER_COMM_OK;
}

void broker_comm_loop_update()
{
    mqtt_client
        .loop(); // Publish pending events, no need to check and log errors here
                 // as network watchdog will catch connection issues
    mqtt_poll_events(); // Poll for events from broker
}

bool broker_comm_is_connected() { return mqtt_client.connected(); }

void broker_comm_register_callbacks(const broker_comm_callbacks_t* cb)
{
    callbacks = cb;
}

/* ###### Private functions implementation ###### */
/**
 * @brief Dispatch one pending broker event to registered callbacks.
 */
static void mqtt_poll_events()
{
    if (mqtt_event_pending == true)
    {
        mqtt_event_pending = false;

        if (callbacks != NULL && callbacks->on_event != NULL)
        {
            callbacks->on_event(&mqtt_pending_event);
        }
    }
}

/**
 * @brief Enqueue one broker event in the pending single-slot buffer.
 *
 * @param[in]   type             Broker event type.
 * @param[in]   remote_ip_value  Remote peer IP associated with the event.
 * @param[in]   has_remote_ip    True if remote_ip_value is valid for this
 * event.
 */
static void mqtt_enqueue_event(broker_comm_event_type_t type,
                               IPAddress remote_ip_value, bool has_remote_ip)
{
    if (mqtt_event_pending == true)
    {
        if (callbacks != NULL && callbacks->on_event_dropped != NULL)
        {
            callbacks->on_event_dropped(type);
        }
        return;
    }

    mqtt_pending_event.type          = type;
    mqtt_pending_event.remote_ip     = remote_ip_value;
    mqtt_pending_event.has_remote_ip = has_remote_ip;
    mqtt_event_pending               = true;
}

/**
 * @brief MQTT callback for incoming broker messages.
 *
 * @param[in]   topic    MQTT topic string.
 * @param[in]   message  MQTT payload buffer.
 * @param[in]   length   MQTT payload length in bytes.
 */
static void mqtt_callback(char* topic, byte* message, unsigned int length)
{
    (void)message;
    (void)length;

    IPAddress parsed_ip;

    /* Timeout by broker. */
    if (strcmp(topic, MQTT_BROKER_TIMEOUT) == 0)
    {
        mqtt_enqueue_event(BROKER_COMM_EVT_SERVER_TIMEOUT, IPAddress(), false);
        return;
    }

    /* Role assignment by broker. */
    if (strncmp(topic, MQTT_BROKER_ROLE_SENDER,
                strlen(MQTT_BROKER_ROLE_SENDER)) == 0 &&
        topic[strlen(MQTT_BROKER_ROLE_SENDER)] == '/')
    {
        const char* ip_part = topic + strlen(MQTT_BROKER_ROLE_SENDER) + 1;
        if (strcmp(ip_part, local_ip_char) == 0)
        {
            mqtt_enqueue_event(BROKER_COMM_EVT_ROLE_SET_SENDER, IPAddress(),
                               false);
        }
        return;
    }

    if (strncmp(topic, MQTT_BROKER_ROLE_RECEIVER,
                strlen(MQTT_BROKER_ROLE_RECEIVER)) == 0 &&
        topic[strlen(MQTT_BROKER_ROLE_RECEIVER)] == '/')
    {
        const char* ip_part = topic + strlen(MQTT_BROKER_ROLE_RECEIVER) + 1;
        if (strcmp(ip_part, local_ip_char) == 0)
        {
            mqtt_enqueue_event(BROKER_COMM_EVT_ROLE_SET_RECEIVER, IPAddress(),
                               false);
        }
        return;
    }

    /* Parse peer signaling event messages. */
    const char*              matched_prefix = nullptr;
    broker_comm_event_type_t matched_event_type;

    /* Peer requesting a call. */
    if (strncmp(topic, MQTT_BROKER_CALLING, strlen(MQTT_BROKER_CALLING)) == 0 &&
        topic[strlen(MQTT_BROKER_CALLING)] == '/')
    {
        matched_prefix     = MQTT_BROKER_CALLING;
        matched_event_type = BROKER_COMM_EVT_PEER_REQUEST;
    }
    /* Peer accepting. */
    else if (strncmp(topic, MQTT_BROKER_ACCEPT, strlen(MQTT_BROKER_ACCEPT)) ==
                 0 &&
             topic[strlen(MQTT_BROKER_ACCEPT)] == '/')
    {
        matched_prefix     = MQTT_BROKER_ACCEPT;
        matched_event_type = BROKER_COMM_EVT_PEER_ACCEPT;
    }
    /* Peer rejecting. */
    else if (strncmp(topic, MQTT_BROKER_REJECT, strlen(MQTT_BROKER_REJECT)) ==
                 0 &&
             topic[strlen(MQTT_BROKER_REJECT)] == '/')
    {
        matched_prefix     = MQTT_BROKER_REJECT;
        matched_event_type = BROKER_COMM_EVT_PEER_REJECT;
    }
    else
    {
        /* Topic not recognized. */
        return;
    }

    const char* ip_part = topic + strlen(matched_prefix) + 1;

    if (parsed_ip.fromString(ip_part) == false)
    {
        APP_LOGW("Invalid IP format in MQTT topic");
        return;
    }

    /* Ignore messages from self. */
    if (strcmp(ip_part, local_ip_char) == 0)
    {
        return;
    }

    mqtt_enqueue_event(matched_event_type, parsed_ip, true);
}
