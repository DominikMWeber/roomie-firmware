/** @file conn_manager.cpp
 *
 * @brief Implementation of connection state management.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

/* ###### Includes ###### */
#include "conn_manager.h"
#include <Arduino.h>
#include <WiFi.h>
#include <stdbool.h>

#define APP_LOG_TAG "app.conn.manager"
#include "app/call_runtime/call_runtime.h" // TODO: dependency is wrong here!
#include "logging/app_log.h"
#include "network/captive_portal/captive_portal.h"
#include "network/coap_comm/coap_comm.h"
#include "network/wifi_manager/wifi_manager.h"
#include "platform/credential_storage/credential_storage.h"

/* ###### Private defines ###### */

#define WIFI_MAX_RETRY_ATTEMPTS  3
#define WIFI_RETRY_DELAY_MS      6000  /* Must be longer than WIFI_CONNECT_TIMEOUT_MS (5s) */
#define PORTAL_SHUTDOWN_DELAY_MS 5000  /* Time for browser to read success popup before AP shuts down */

/**
 * @brief Connection sequence steps.
 *
 * Connection order: Provisioning → WiFi → ModuleInit → Done.
 */
typedef enum
{
    CONN_STEP_PROVISION,    ///< Load or provision WiFi credentials
    CONN_STEP_WIFI,         ///< Connect to WiFi network
    CONN_STEP_INIT_MODULES, ///< Initialize network-dependent modules
    CONN_STEP_DONE          ///< Connection sequence complete
} conn_step_t;

/* ###### Private variables ###### */
static conn_step_t    conn_step                   = CONN_STEP_PROVISION;
static bool           network_modules_initialized = false;
static bool           provisioning_portal_started = false;
static uint8_t        wifi_retry_count            = 0;
static unsigned long  last_wifi_attempt           = 0;
static unsigned long  portal_connected_at_ms      = 0;

/* Registered callbacks. */
static const conn_manager_callbacks_t* callbacks = NULL;

/* ###### Private functions ###### */

/**
 * @brief   Handle WiFi provisioning through captive portal.
 */
static void conn_handle_provisioning_step()
{
    char ssid[32]     = {0};
    char password[64] = {0};

    if (CRED_STORAGE_OK == credential_storage_load_wifi(ssid, sizeof(ssid), password, sizeof(password)))
    {
        conn_step = CONN_STEP_WIFI;
        return;
    }

    if (false == provisioning_portal_started)
    {
        APP_LOGI("No WiFi credentials found. Starting captive portal...");

        if (captive_portal_init() != CAPTIVE_PORTAL_OK)
        {
            APP_LOGE("Failed to initialize captive portal");
            return;
        }

        if (captive_portal_start() != CAPTIVE_PORTAL_OK)
        {
            APP_LOGE("Failed to start captive portal");
            return;
        }

        provisioning_portal_started = true;
        APP_LOGI("Captive portal started. Waiting for user to provide WiFi "
                 "credentials...");
        return;
    }
}

/**
 * @brief   Stop the captive portal after a short delay once the connection is
 *          confirmed. Called every loop tick; exits early if not applicable.
 */
static void conn_handle_portal_shutdown()
{
    if (portal_connected_at_ms == 0 || !captive_portal_is_running())
    {
        return;
    }
    if (millis() - portal_connected_at_ms >= PORTAL_SHUTDOWN_DELAY_MS)
    {
        APP_LOGI("Stopping captive portal");
        captive_portal_stop();
        provisioning_portal_started = false;
        portal_connected_at_ms     = 0;
    }
}

/**
 * @brief   Handle WiFi connection.
 *
 * On first connect advances to module init; on reconnect fires on_connected
 * directly since modules are already initialized.
 */
static void conn_handle_wifi_step()
{
    if (wifi_connect() == true)
    {
        wifi_retry_count = 0;

        if (provisioning_portal_started)
        {
            captive_portal_confirm_connection();
            portal_connected_at_ms = millis();
        }

        if (true == network_modules_initialized)
        {
            APP_LOGI("WiFi reconnected");
            coap_comm_connect();
            conn_step = CONN_STEP_DONE;

            if (NULL != callbacks && NULL != callbacks->on_connected)
            {
                callbacks->on_connected();
            }
        }
        else
        {
            conn_step = CONN_STEP_INIT_MODULES;
        }
    }
    else
    {
        if (provisioning_portal_started)
        {
            unsigned long current_time = millis();
            if (current_time - last_wifi_attempt >= WIFI_RETRY_DELAY_MS)
            {
                wifi_retry_count++;
                last_wifi_attempt = current_time;
                APP_LOGW("WiFi attempt %d/%d failed", wifi_retry_count, WIFI_MAX_RETRY_ATTEMPTS);
                if (wifi_retry_count >= WIFI_MAX_RETRY_ATTEMPTS)
                {
                    APP_LOGE("WiFi connection failed after %d attempts",
                             WIFI_MAX_RETRY_ATTEMPTS);
                    captive_portal_notify_connection_failed();
                    wifi_retry_count = 0;
                    conn_step        = CONN_STEP_PROVISION;
                }
            }
        }
    }
}

/**
 * @brief   Initialize network-dependent modules.
 *
 * Called once after initial WiFi connection.
 */
static void conn_handle_module_init_step()
{
    coap_comm_init();
    coap_comm_connect();
    call_runtime_init_stream();
    network_modules_initialized = true;
    conn_step = CONN_STEP_DONE;

    APP_LOGI("Network modules initialized");

    if (NULL != callbacks && NULL != callbacks->on_connected)
    {
        callbacks->on_connected();
    }
}

/* ###### Public functions ###### */

int conn_manager_init()
{
    conn_step                   = CONN_STEP_PROVISION;
    network_modules_initialized = false;
    provisioning_portal_started = false;

    return CONN_MANAGER_OK;
}

void conn_manager_loop_update()
{
    conn_handle_portal_shutdown();

    switch (conn_step)
    {
    case CONN_STEP_PROVISION:
        conn_handle_provisioning_step();
        break;

    case CONN_STEP_WIFI:
        conn_handle_wifi_step();
        break;

    case CONN_STEP_INIT_MODULES:
        conn_handle_module_init_step();
        break;

    case CONN_STEP_DONE:
        break;
    }
}

void conn_manager_watchdog_loop_update()
{
    conn_handle_portal_shutdown();

    static bool          was_connected   = true;
    static bool          last_wifi_ok    = true;
    static unsigned long not_ok_since_ms = 0;

    static const unsigned long WATCHDOG_DEBOUNCE_MS = 1500;

    wl_status_t wifi_status = WiFi.status();
    bool        wifi_ok     = (wifi_status == WL_CONNECTED);

    if (wifi_ok != last_wifi_ok)
    {
        APP_LOGW("Watchdog: WiFi status changed (ok=%d, status=%d)", wifi_ok,
                 (int)wifi_status);
        last_wifi_ok = wifi_ok;
    }

    if (false == wifi_ok)
    {
        if (0 == not_ok_since_ms)
        {
            not_ok_since_ms = millis();
        }
    }
    else
    {
        not_ok_since_ms = 0;
    }

    if (false == wifi_ok && true == was_connected &&
        0 != not_ok_since_ms &&
        millis() - not_ok_since_ms >= WATCHDOG_DEBOUNCE_MS)
    {
        APP_LOGW("Watchdog: WiFi connection lost (status=%d)", (int)wifi_status);

        if (NULL != callbacks && NULL != callbacks->on_disconnected)
        {
            callbacks->on_disconnected();
        }

        was_connected = false;
    }

    if (true == wifi_ok)
    {
        was_connected = true;
    }
}

void conn_manager_reset()
{
    conn_step                   = CONN_STEP_PROVISION;
    provisioning_portal_started = false;
}

void conn_manager_register_callbacks(const conn_manager_callbacks_t* cb)
{
    callbacks = cb;
}
