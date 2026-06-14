/** @file broker_role_manager.c
 *
 * @brief Half-duplex role manager for the embedded MQTT broker.
 *        Port of RoomieRoleManager.py — no threads needed (single-threaded Arduino loop).
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#include "broker_role_manager.h"

#define APP_LOG_TAG "network.embedded.broker.roles"
#include "logging/app_log.h"

#include "network/broker_comm/mqtt_topics.h"

#include <string.h>
#include <stdio.h>
#include <stdbool.h>
#include "esp_timer.h"

/* ###### Private defines ###### */
#define IP_BUF_LEN   16U
#define TOPIC_BUF_LEN 64U

/* ###### Private types ###### */
typedef enum
{
    ROLE_RECEIVER = 0,
    ROLE_SENDER,
} device_role_t;

/* ###### Private variables ###### */
static char dev_a_ip[IP_BUF_LEN];
static char dev_b_ip[IP_BUF_LEN];
static device_role_t dev_a_role;
static device_role_t dev_b_role;
static uint32_t protected_start_ms;
static broker_role_publish_fn_t s_publish_fn;

/* ###### Private functions ###### */
static uint32_t get_ms(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000LL);
}

static bool ip_is_a(const char *ip)
{
    return (strncmp(ip, dev_a_ip, IP_BUF_LEN) == 0);
}

static bool ip_is_b(const char *ip)
{
    return (strncmp(ip, dev_b_ip, IP_BUF_LEN) == 0);
}

static device_role_t *role_of(const char *ip)
{
    if (ip_is_a(ip))
    {
        return &dev_a_role;
    }

    if (ip_is_b(ip))
    {
        return &dev_b_role;
    }

    return NULL;
}

static device_role_t *other_role_of(const char *ip)
{
    if (ip_is_a(ip))
    {
        return &dev_b_role;
    }

    if (ip_is_b(ip))
    {
        return &dev_a_role;
    }

    return NULL;
}

static bool has_sender(void)
{
    return (dev_a_role == ROLE_SENDER || dev_b_role == ROLE_SENDER);
}

static void notify(void)
{
    char topic[TOPIC_BUF_LEN];

    if (s_publish_fn == NULL)
    {
        return;
    }

    snprintf(topic, sizeof(topic), "%s/%s",
             (dev_a_role == ROLE_SENDER) ? MQTT_BROKER_ROLE_SENDER
                                         : MQTT_BROKER_ROLE_RECEIVER,
             dev_a_ip);
    s_publish_fn(topic);

    snprintf(topic, sizeof(topic), "%s/%s",
             (dev_b_role == ROLE_SENDER) ? MQTT_BROKER_ROLE_SENDER
                                         : MQTT_BROKER_ROLE_RECEIVER,
             dev_b_ip);
    s_publish_fn(topic);
}

/* ###### Public function implementation ###### */
void broker_role_manager_init(const char *ip_a,
                              const char *ip_b,
                              broker_role_publish_fn_t publish_fn)
{
    snprintf(dev_a_ip, sizeof(dev_a_ip), "%s", ip_a);
    snprintf(dev_b_ip, sizeof(dev_b_ip), "%s", ip_b);
    dev_a_role = ROLE_RECEIVER;
    dev_b_role = ROLE_RECEIVER;
    protected_start_ms = 0U;
    s_publish_fn = publish_fn;

    APP_LOGI("Role manager initialized: A=%s B=%s", dev_a_ip, dev_b_ip);
}

void broker_role_manager_reset(void)
{
    dev_a_role = ROLE_RECEIVER;
    dev_b_role = ROLE_RECEIVER;
    protected_start_ms = 0U;
}

void broker_role_manager_request(const char *ip)
{
    device_role_t *role = role_of(ip);

    if (role == NULL)
    {
        APP_LOGW("Role request from unknown IP: %s", ip);
        return;
    }

    if (!has_sender())
    {
        /* No current sender: grant immediately. */
        *role = ROLE_SENDER;
        *other_role_of(ip) = ROLE_RECEIVER;
        protected_start_ms = get_ms();
        APP_LOGI("Role granted to %s (no prior sender)", ip);
        notify();
    }
    else if (*role == ROLE_SENDER)
    {
        /* Already sender: no-op. */
    }
    else
    {
        /* Receiver requesting while another is sender. */
        if ((get_ms() - protected_start_ms) >= BROKER_ROLE_PROTECTED_MS)
        {
            dev_a_role = ROLE_RECEIVER;
            dev_b_role = ROLE_RECEIVER;
            *role = ROLE_SENDER;
            protected_start_ms = get_ms();
            APP_LOGI("Role preempted by %s (protected window expired)", ip);
            notify();
        }
        else
        {
            APP_LOGI("Role request from %s ignored (within protected window)", ip);
        }
    }
}

void broker_role_manager_release(const char *ip)
{
    device_role_t *role = role_of(ip);

    if (role == NULL)
    {
        APP_LOGW("Role release from unknown IP: %s", ip);
        return;
    }

    if (*role == ROLE_SENDER)
    {
        dev_a_role = ROLE_RECEIVER;
        dev_b_role = ROLE_RECEIVER;
        APP_LOGI("Role released by %s, all devices now receivers", ip);
        notify();
    }
}
