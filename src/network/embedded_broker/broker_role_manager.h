/** @file broker_role_manager.h
 *
 * @brief Half-duplex role manager for the embedded MQTT broker.
 *        Port of RoomieRoleManager.py — no threads needed (single-threaded Arduino loop).
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#ifndef __BROKER_ROLE_MANAGER_H__
#define __BROKER_ROLE_MANAGER_H__

#ifdef __cplusplus
extern "C"
{
#endif

/* Protected speaking window in milliseconds before another device may preempt. */
#define BROKER_ROLE_PROTECTED_MS 5000U

/**
 * @brief Callback used by the role manager to publish a role assignment topic.
 *
 * @param[in] topic  Full MQTT topic string (e.g. "intercom/broker/role_sender/x.x.x.x").
 *                   Payload is always empty — IP is encoded in the topic.
 */
typedef void (*broker_role_publish_fn_t)(const char *topic);

/**
 * @brief Initialize the role manager with the two call participants.
 *        Both devices start in RECEIVER role.
 *
 * @param[in] ip_a       IP address of device A.
 * @param[in] ip_b       IP address of device B.
 * @param[in] publish_fn Callback to publish role assignment topics.
 */
void broker_role_manager_init(const char *ip_a,
                              const char *ip_b,
                              broker_role_publish_fn_t publish_fn);

/**
 * @brief Reset both devices to RECEIVER role (call on call end).
 */
void broker_role_manager_reset(void);

/**
 * @brief Process a sender role request from a device.
 *
 * @param[in] ip  IP address of the requesting device.
 */
void broker_role_manager_request(const char *ip);

/**
 * @brief Process a sender role release from a device.
 *
 * @param[in] ip  IP address of the releasing device.
 */
void broker_role_manager_release(const char *ip);

#ifdef __cplusplus
}
#endif

#endif /* __BROKER_ROLE_MANAGER_H__ */
