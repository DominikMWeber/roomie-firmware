/** @file wifi_manager.cpp
 *
 * @brief Implements WiFi connection management for Roomie firmware.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#include "wifi_manager.h"
#include <WiFi.h>
#include <esp_timer.h>

#define APP_LOG_TAG "app.wifi.manager"
#include "logging/app_log.h"
#include "network/captive_portal/captive_portal.h"
#include "platform/credential_storage/credential_storage.h"

static bool wifi_event_handler_registered = false;

static void wifi_event_handler(WiFiEvent_t event, WiFiEventInfo_t info)
{
#if defined(ARDUINO_EVENT_WIFI_STA_DISCONNECTED)
    if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED)
    {
        APP_LOGW("WiFi STA disconnected (reason=%d)",
                 info.wifi_sta_disconnected.reason);
    }
    else if (event == ARDUINO_EVENT_WIFI_STA_GOT_IP)
    {
        APP_LOGI("WiFi STA got IP: %s", WiFi.localIP().toString().c_str());
    }
    else if (event == ARDUINO_EVENT_WIFI_STA_CONNECTED)
    {
        APP_LOGI("WiFi STA connected to AP");
    }
#elif defined(SYSTEM_EVENT_STA_DISCONNECTED)
    if (event == SYSTEM_EVENT_STA_DISCONNECTED)
    {
        APP_LOGW("WiFi STA disconnected (reason=%d)", info.disconnected.reason);
    }
    else if (event == SYSTEM_EVENT_STA_GOT_IP)
    {
        APP_LOGI("WiFi STA got IP: %s", WiFi.localIP().toString().c_str());
    }
    else if (event == SYSTEM_EVENT_STA_CONNECTED)
    {
        APP_LOGI("WiFi STA connected to AP");
    }
#else
    (void)event;
    (void)info;
#endif
}

bool wifi_connect()
{
    static bool    connection_started = false;
    static int64_t start_time_us      = 0;

    int status = wifi_get_status();

    // Already connected
    if (WL_CONNECTED == status)
    {
        connection_started = false;
        APP_LOGI("WiFi connected");
        return true;
    }

    if (false == wifi_event_handler_registered)
    {
        WiFi.onEvent(wifi_event_handler);
        wifi_event_handler_registered = true;
    }

    // Reset and retry on timeout
    if (true == connection_started && (esp_timer_get_time() - start_time_us >
                                       WIFI_CONNECT_TIMEOUT_MS * 1000LL))
    {
        APP_LOGE("Connection timeout, retrying...");
        connection_started = false;
    }

    // Start connection only once (or after reset/timeout)
    if (false == connection_started)
    {
        char ssid[32]     = {0};
        char password[64] = {0};

        // Prefer pending credentials from the captive portal; fall back to NVS
        if (captive_portal_get_pending_credentials(ssid, sizeof(ssid), password,
                                                   sizeof(password)) == false)
        {
            if (credential_storage_has_wifi() != CRED_STORAGE_OK)
            {
                APP_LOGE("No WiFi credentials available");
                return false;
            }

            if (credential_storage_load_wifi(ssid, 32, password, 64) != 0)
            {
                APP_LOGE("Failed to load stored WiFi credentials");
                return false;
            }
        }

        /* Use AP+STA if an AP is already running (captive portal), so the
         * portal HTTP server stays reachable during WiFi connection.
         * Check both WIFI_AP and WIFI_AP_STA to handle retries correctly. */
        wifi_mode_t current_mode = WiFi.getMode();
        wifi_mode_t mode =
            (current_mode == WIFI_AP || current_mode == WIFI_AP_STA)
                ? WIFI_AP_STA
                : WIFI_STA;

        WiFi.mode(mode);
        WiFi.persistent(false);
        WiFi.setAutoReconnect(true);
        WiFi.setSleep(false);
        WiFi.disconnect();

        delay(100);
        WiFi.begin(ssid, password);
        APP_LOGI("WiFi connecting to SSID: %s", ssid);
        connection_started = true;
        start_time_us      = esp_timer_get_time(); // Record when we started
    }

    return false;
}

int wifi_get_status() { return static_cast<int>(WiFi.status()); }

bool wifi_is_connected() { return (WL_CONNECTED == wifi_get_status()); }

void wifi_disconnect()
{
    WiFi.disconnect();
    APP_LOGI("WiFi disconnected");
}

IPAddress wifi_get_local_ip() { return WiFi.localIP(); }

String wifi_get_mac_address() { return WiFi.macAddress(); }

String wifi_get_device_id()
{
    return "esp32-intercom-" + wifi_get_mac_address();
}
