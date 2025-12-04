/** @file wifi_manager.cpp
 *
 * @brief Implements WiFi connection management for Roomie firmware.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#include "wifi_manager.h"
#include <WiFi.h>
#include "credentials.h"

void wifi_init()
{
    // No hardware init needed for ESP32 WiFi.
    // Placeholder for future use.
}

bool wifi_connect()
{
    wl_status_t status = WiFi.status();

    if (status == WL_CONNECTED)
    {
        return true;
    }

    // Only start connection if not already connecting or connected
    if (status != WL_IDLE_STATUS && status != WL_DISCONNECTED)
    {
        // Already connecting, just wait
        return false;
    }

    WiFi.disconnect();
    delay(100);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    WiFi.setSleep(false); // Disable power saving, reduces UDP latency
    Serial.println("WiFi connecting...");
    return false;
}

bool wifi_is_connected()
{
    return (WiFi.status() == WL_CONNECTED);
}

void wifi_disconnect()
{
    WiFi.disconnect();
    Serial.println("WiFi disconnected.");
}