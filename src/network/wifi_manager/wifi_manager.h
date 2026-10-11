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
#include <stdint.h>

#ifdef __cplusplus
class IPAddress;
class String;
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

    /**
     * @brief   Start the WiFi access point with the provided SSID.
     *
     * @param ssid      SSID to advertise for the AP.
     * @param channel   WiFi channel to use.
     * @param max_clients Maximum number of clients allowed.
     *
     * @return  true on success, false otherwise.
     */
    bool wifi_start_ap(const char* ssid, uint8_t channel, uint8_t max_clients);

    /**
     * @brief   Stop the WiFi access point and return to station mode.
     *
     * @return  true on success, false otherwise.
     */
    bool wifi_stop_ap();

    /**
     * @brief   Get the MAC address of the access point interface.
     *
     * @param mac_out Buffer to receive the 6-byte MAC address.
     *
     * @return  true on success, false otherwise.
     */
    bool wifi_get_ap_mac_address(uint8_t mac_out[6]);

    /**
     * @brief   Wait for a specified amount of time using ESP timer functions.
     *
     * @param ms Milliseconds to wait.
     */
    void wifi_delay_ms(uint32_t ms);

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
