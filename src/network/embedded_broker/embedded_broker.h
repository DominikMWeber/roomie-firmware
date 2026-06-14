/** @file embedded_broker.h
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

#ifndef __EMBEDDED_BROKER_H__
#define __EMBEDDED_BROKER_H__

#include <stdbool.h>

#ifdef __cplusplus
extern "C"
{
#endif

    /**
     * @brief Initialize the embedded MQTT broker and call FSM.
     *        Call after WiFi is connected, before broker_comm_init().
     *
     * @return true on success, false if broker failed to start.
     */
    bool embedded_broker_init(void);

    /**
     * @brief Returns true if this device is running the embedded broker.
     *        Reads device mode from NVS once and caches the result.
     */
    bool embedded_broker_is_active(void);

#ifdef __cplusplus
}
#endif

#endif /* __EMBEDDED_BROKER_H__ */
