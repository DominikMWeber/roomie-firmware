/** @file wifi_manager.h
 *
 * @brief Provides WiFi connection management for Roomie firmware.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#ifndef __WIFI_MANAGER_H__
#define __WIFI_MANAGER_H__

#include <Arduino.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C"
{
#endif

    /**
     * @brief   Initialize WiFi subsystem on this device.
     *
     * @return  void
     */
    void wifi_init();

    /**
     * @brief   Attempt to connect to WiFi network. Single attempt, non-blocking.
     *
     * @return  bool: True if already connected, else false.
     */
    bool wifi_connect();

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
}
#endif

#endif // __WIFI_MANAGER_H__