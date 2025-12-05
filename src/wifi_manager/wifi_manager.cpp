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

bool wifi_connect()
{
    static bool connection_started = false;
    static unsigned long start_time = 0;

    wl_status_t status = WiFi.status();

    // Already connected
    if (status == WL_CONNECTED)
    {
        connection_started = false;
        Serial.println("WiFi connected.");
        return true;
    }

    // Reset and retry on failure
    if (status == WL_CONNECT_FAILED || status == WL_NO_SSID_AVAIL)
    {
        Serial.println("WiFi connection failed, retrying...");
        connection_started = false;
    }
    // Reset and retry on timeout
    else if (connection_started && (millis() - start_time > WIFI_CONNECT_TIMEOUT_MS))
    {
        Serial.println("WiFi connection timeout, retrying...");
        connection_started = false;
    }

    // Start connection only once (or after reset/timeout)
    if (!connection_started)
    {
        WiFi.disconnect();
        delay(100);
        WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
        WiFi.setSleep(false);
        Serial.println("WiFi connecting...");
        connection_started = true;
        start_time = millis(); // Record when we started
    }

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