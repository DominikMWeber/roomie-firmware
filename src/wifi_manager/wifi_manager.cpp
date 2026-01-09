/** @file wifi_manager.cpp
 *
 * @brief Implements WiFi connection management for Roomie firmware.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#include "wifi_manager.h"
#include <WiFi.h>
// Logging includes
#define APP_LOG_TAG "app.wifi.manager"
#include "logging/app_log.h"
// Application includes
#include "credential_storage/credential_storage.h"

bool wifi_connect()
{
    static bool connection_started = false;
    static unsigned long start_time = 0;
    static char ssid[32] = {0};
    static char password[64] = {0};
    static bool credentials_loaded = false;

    wl_status_t status = WiFi.status();

    // Already connected
    if (WL_CONNECTED == status)
    {
        connection_started = false;
        APP_LOGI("WiFi connected");
        return true;
    }

    // Load credentials from storage on first attempt
    if (false == credentials_loaded)
    {
        if (credential_storage_load_wifi(ssid, 32, password, 64) != 0)
        {
            APP_LOGE("No WiFi credentials available");
            return false;
        }
        credentials_loaded = true;
        connection_started = false; // Force reconnection attempt with loaded credentials
    }

    // Reset and retry on failure
    if (WL_CONNECT_FAILED == status || WL_NO_SSID_AVAIL == status)
    {
        APP_LOGE("Connection failed, retrying...");
        connection_started = false;
    }
    // Reset and retry on timeout
    else if (true == connection_started && (millis() - start_time > WIFI_CONNECT_TIMEOUT_MS))
    {
        APP_LOGE("Connection timeout, retrying...");
        connection_started = false;
    }

    // Start connection only once (or after reset/timeout)
    if (false == connection_started)
    {
        WiFi.disconnect();
        delay(100);
        WiFi.begin(ssid, password);
        WiFi.setSleep(false);
        APP_LOGI("WiFi connecting to SSID: %s\n", ssid);
        connection_started = true;
        start_time = millis(); // Record when we started
    }

    return false;
}

bool wifi_is_connected()
{
    return (WL_CONNECTED == WiFi.status());
}

void wifi_disconnect()
{
    WiFi.disconnect();
    APP_LOGI("WiFi disconnected");
}

IPAddress wifi_get_local_ip()
{
    return WiFi.localIP();
}

String wifi_get_mac_address()
{
    return WiFi.macAddress();
}

String wifi_get_device_id()
{
    return "esp32-intercom-" + wifi_get_mac_address();
}