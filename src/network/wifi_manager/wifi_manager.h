/** @file wifi_manager.h
 *
 * @brief Provides WiFi connection management for Roomie firmware.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#ifndef __WIFI_MANAGER_H__
#define __WIFI_MANAGER_H__

#include <stdbool.h>

#ifdef __cplusplus
#include <Arduino.h>
#endif

#ifdef __cplusplus
extern "C"
{
#endif

/* WiFi connection timeout in milliseconds */
#define WIFI_CONNECT_TIMEOUT_MS 5000

    /**
     * @brief   Attempt to connect to WiFi network. Single attempt,
     * non-blocking.
     *
     * @return  bool: True if already connected, else false.
     */
    bool wifi_connect();

    /**
     * @brief   Get the raw WiFi status value.
     *
     * @return  int: Current WiFi status value.
     */
    int wifi_get_status();

    /**
     * @brief   Check if WiFi is currently connected.
     *
     * @return  bool: True if connected, else false.
     */
    bool wifi_is_connected();

    /**
     * @brief   Disconnect from WiFi network.
     *
     * @return  void
     */
    void wifi_disconnect();

#ifdef __cplusplus
    /**
     * @brief Get the local IP address of the device.
     *
     * @return IPAddress: The local IP address.
     */
    IPAddress wifi_get_local_ip();

    /**
     * @brief Get the MAC address as a string.
     *
     * @return String: The MAC address (e.g., "AA:BB:CC:DD:EE:FF").
     */
    String wifi_get_mac_address();

    /**
     * @brief Get a unique device ID based on MAC address.
     *
     * @return String: Device ID (e.g., "esp32-intercom-AABBCCDDEEFF").
     */
    String wifi_get_device_id();
#endif

#ifdef __cplusplus
}
#endif

#endif // __WIFI_MANAGER_H__
