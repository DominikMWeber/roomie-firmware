/** @file embedded_broker.cpp
 *
 * @brief Embedded MQTT broker module.
 *        Wraps sMQTTBroker, routes intercom/dev/# messages to the call FSM,
 *        and publishes intercom/broker/# responses.
 *        Only active when device mode is "broker" (configured via captive
 * portal).
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#include "embedded_broker.h"
#include "broker_call_fsm.h"

#define APP_LOG_TAG "network.embedded.broker"
#include "logging/app_log.h"

#include "network/broker_comm/mqtt_topics.h"
#include "platform/credential_storage/credential_storage.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <sMQTTBroker.h>
#include <stdio.h>
#include <string.h>

/* ###### Private defines ###### */
#define BROKER_TASK_STACK_SIZE 4096U
#define BROKER_TASK_PRIORITY   5U
#define BROKER_TASK_PERIOD_MS  10U
#define DEVICE_MODE_BUF_LEN    16U
#define IP_BUF_LEN             16U
#define TOPIC_BUF_LEN          64U
#define TOPIC_DEV_PREFIX       "intercom/dev/"
#define TOPIC_DEV_PREFIX_LEN   (sizeof(TOPIC_DEV_PREFIX) - 1U)

/* ###### Private types ###### */

/**
 * @brief sMQTTBroker subclass that intercepts intercom/dev/# messages
 *        and routes them to the call FSM.
 */
class RoomieBroker : public sMQTTBroker
{
  public:
    bool onEvent(sMQTTEvent* event) override
    {
        if (event->Type() != Public_sMQTTEventType)
        {
            return true;
        }

        auto*              msg     = static_cast<sMQTTPublicClientEvent*>(event);
        const std::string& topic   = msg->Topic();
        const std::string  payload = msg->Payload();

        /* Only handle device-side topics. */
        if (topic.rfind(TOPIC_DEV_PREFIX, 0) != 0)
        {
            return true;
        }

        /* Event type is the part after "intercom/dev/". Source IP is payload. */
        const char* evt_str   = topic.c_str() + TOPIC_DEV_PREFIX_LEN;
        const char* source_ip = payload.c_str();

        broker_call_evt_t evt;

        if (strcmp(evt_str, "calling") == 0)
        {
            evt = BROKER_EVT_CALLING;
        }
        else if (strcmp(evt_str, "accept") == 0)
        {
            evt = BROKER_EVT_ACCEPT;
        }
        else if (strcmp(evt_str, "reject") == 0)
        {
            evt = BROKER_EVT_REJECT;
        }
        else if (strcmp(evt_str, "talk_request") == 0)
        {
            evt = BROKER_EVT_TALK_REQUEST;
        }
        else if (strcmp(evt_str, "talk_release") == 0)
        {
            evt = BROKER_EVT_TALK_RELEASE;
        }
        else
        {
            return true;
        }

        APP_LOGI("Broker rx: %s from %s", topic.c_str(), source_ip);
        broker_call_fsm_dispatch(evt, source_ip);

        return true;
    }
};

/* ###### Private variables ###### */
static RoomieBroker s_broker;
static bool         s_active      = false;
static bool         s_mode_cached = false;
static bool         s_initialized = false;

/* ###### Private functions ###### */

static void broker_task(void* arg)
{
    (void)arg;
    for (;;)
    {
        s_broker.update();
        broker_call_fsm_tick();
        vTaskDelay(pdMS_TO_TICKS(BROKER_TASK_PERIOD_MS));
    }
}

/**
 * @brief Publish callback passed to the call FSM and role manager.
 *        Publishes via the embedded broker to all connected clients.
 */
static void broker_publish(const char* topic)
{
    APP_LOGI("Broker tx: %s", topic);
    s_broker.publish(topic, "");
}

/* ###### Public function implementation ###### */
bool embedded_broker_init(void)
{
    broker_call_fsm_init(broker_publish);

    APP_LOGI("Starting embedded MQTT broker on port %d...", MQTT_PORT);
    bool broker_ok = s_broker.init(MQTT_PORT);
    APP_LOGI("sMQTTBroker.init() returned: %d", (int)broker_ok);

    if (!broker_ok)
    {
        APP_LOGE("Failed to start embedded MQTT broker on port %d", MQTT_PORT);
        return false;
    }

    s_active      = true;
    s_initialized = true;
    APP_LOGI("Embedded MQTT broker started on port %d", MQTT_PORT);

    if (xTaskCreate(broker_task, "broker", BROKER_TASK_STACK_SIZE, NULL,
                    BROKER_TASK_PRIORITY, NULL) != pdPASS)
    {
        APP_LOGE("Failed to create broker task");
        s_active = false;
        return false;
    }

    APP_LOGI("Broker task started");
    return true;
}

bool embedded_broker_is_active(void)
{
    if (s_mode_cached)
    {
        return s_active;
    }

    char mode[DEVICE_MODE_BUF_LEN];

    if (credential_storage_load_device_mode(mode, sizeof(mode)) !=
        CRED_STORAGE_OK)
    {
        /* No mode stored: default to client. */
        s_active      = false;
        s_mode_cached = true;
        return false;
    }

    s_active      = (strncmp(mode, "broker", DEVICE_MODE_BUF_LEN) == 0);
    s_mode_cached = true;

    return s_active;
}
