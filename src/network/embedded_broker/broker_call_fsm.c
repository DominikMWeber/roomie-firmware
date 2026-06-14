/** @file broker_call_fsm.c
 *
 * @brief Call signaling FSM for the embedded MQTT broker.
 *        Port of the StateMachine / ReadyState / CallingState / DuringCallState
 *        classes in roomie_mqtt_handler.py.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#include "broker_call_fsm.h"
#include "broker_role_manager.h"

#define APP_LOG_TAG "network.embedded.broker.fsm"
#include "logging/app_log.h"

#include "network/broker_comm/mqtt_topics.h"

#include "esp_timer.h"
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

/* ###### Private defines ###### */
#define IP_BUF_LEN    16U
#define TOPIC_BUF_LEN 64U

/* ###### Private types ###### */
typedef enum
{
    FSM_READY = 0,
    FSM_CALLING,
    FSM_DURING_CALL,

} call_fsm_state_t;

/* ###### Private variables ###### */
static call_fsm_state_t         s_state;
static char                     s_caller_ip[IP_BUF_LEN];
static char                     s_accepting_ip[IP_BUF_LEN];
static uint32_t                 s_calling_start_ms;
static broker_call_publish_fn_t s_publish_fn;

/* ###### Private functions ###### */
static uint32_t get_ms(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000LL);
}

static void publish(const char* topic)
{
    if (s_publish_fn != NULL)
    {
        s_publish_fn(topic);
    }
}

static void publish_fmt(const char* prefix, const char* ip)
{
    char topic[TOPIC_BUF_LEN];
    snprintf(topic, sizeof(topic), "%s/%s", prefix, ip);
    publish(topic);
}

static void enter_ready(void)
{
    s_state           = FSM_READY;
    s_caller_ip[0]    = '\0';
    s_accepting_ip[0] = '\0';
    broker_role_manager_reset();
    APP_LOGI("Call FSM -> READY");
}

static void enter_calling(const char* caller_ip)
{
    s_state = FSM_CALLING;
    snprintf(s_caller_ip, sizeof(s_caller_ip), "%s", caller_ip);
    s_calling_start_ms = get_ms();
    APP_LOGI("Call FSM -> CALLING (caller=%s)", s_caller_ip);
    publish_fmt(MQTT_BROKER_CALLING, s_caller_ip);
}

static void enter_during_call(const char* accepting_ip)
{
    s_state = FSM_DURING_CALL;
    snprintf(s_accepting_ip, sizeof(s_accepting_ip), "%s", accepting_ip);
    APP_LOGI("Call FSM -> DURING_CALL (caller=%s, accepting=%s)", s_caller_ip,
             s_accepting_ip);

    broker_role_manager_init(s_caller_ip, s_accepting_ip, s_publish_fn);
    publish_fmt(MQTT_BROKER_ACCEPT, s_accepting_ip);
}

/* ###### Public function implementation ###### */
void broker_call_fsm_init(broker_call_publish_fn_t publish_fn)
{
    s_publish_fn = publish_fn;
    enter_ready();
    APP_LOGI("Call FSM initialized.");
}

void broker_call_fsm_dispatch(broker_call_evt_t evt, const char* source_ip)
{
    switch (s_state)
    {
    case FSM_READY:
    {
        if (evt == BROKER_EVT_CALLING)
        {
            enter_calling(source_ip);
        }
        break;
    }

    case FSM_CALLING:
    {
        if (evt == BROKER_EVT_ACCEPT)
        {
            /* Accept must come from the peer of the caller, not the caller
             * itself. */
            if (strncmp(source_ip, s_caller_ip, IP_BUF_LEN) != 0)
            {
                enter_during_call(source_ip);
            }
        }
        else if (evt == BROKER_EVT_REJECT)
        {
            publish_fmt(MQTT_BROKER_REJECT, source_ip);
            enter_ready();
        }
        break;
    }

    case FSM_DURING_CALL:
    {
        if (evt == BROKER_EVT_REJECT)
        {
            publish_fmt(MQTT_BROKER_REJECT, source_ip);
            enter_ready();
        }
        else if (evt == BROKER_EVT_TALK_REQUEST)
        {
            broker_role_manager_request(source_ip);
        }
        else if (evt == BROKER_EVT_TALK_RELEASE)
        {
            broker_role_manager_release(source_ip);
        }
        break;
    }
    }
}

void broker_call_fsm_tick(void)
{
    if (s_state == FSM_CALLING)
    {
        if ((get_ms() - s_calling_start_ms) >= BROKER_CALL_TIMEOUT_MS)
        {
            APP_LOGW("Call FSM: CALLING timeout, returning to READY");
            publish(MQTT_BROKER_TIMEOUT);
            enter_ready();
        }
    }
}
