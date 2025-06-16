/** @file app_context.h
 *
 * @brief Provides access to all relevant ressources of the firmware.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#ifndef __APP_CONTEXT_H__
#define __APP_CONTEXT_H__

#include <WiFiUdp.h>
#include <PubSubClient.h>
#include "mic_drv.h"
#include "spk_drv.h"

typedef struct
{
    WiFiUDP *udp;
    PubSubClient *mqtt_client;
    mic_drv_t *mic_drv;
    spk_drv_t *spk_drv;
    char *local_ip_string;
    const char *mqtt_calling_topic;
    const char *mqtt_reject_topic;
    const char *mqtt_accept_topic;
} app_context_t;

#endif /* __APP_CONTEXT_H__ */
