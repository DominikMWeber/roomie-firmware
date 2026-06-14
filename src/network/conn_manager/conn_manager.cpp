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
#include "logging/app_log.h"
#include "app/call_runtime/call_runtime.h" // TODO: dependency is wrong here!
#include "network/captive_portal/captive_portal.h"
#include "network/wifi_manager/wifi_manager.h"
#include "network/broker_comm/broker_comm.h"
#include "network/embedded_broker/embedded_broker.h"
#include "platform/credential_storage/credential_storage.h"

/* ###### Private defines ###### */

#define WIFI_MAX_RETRY_ATTEMPTS 3
#define WIFI_RETRY_DELAY_MS 6000 // Must be longer than WIFI_CONNECT_TIMEOUT_MS (5s)

/**
 * @brief Connection sequence steps.
 *
 * Connection order must be: 1. Provisioning, 2. WiFi, 3. Module init, 4. MQTT, 5. Done.
 * This ensures all dependencies are satisfied in the correct order.
 */
typedef enum
{
    CONN_STEP_PROVISION,    ///< Load or provision WiFi credentials
    CONN_STEP_WIFI,         ///< Connect to WiFi network
    CONN_STEP_INIT_MODULES, ///< Initialize network-dependent modules (MQTT, call)
    CONN_STEP_MQTT,         ///< Connect to MQTT broker
    CONN_STEP_DONE          ///< Connection sequence complete

} conn_step_t;

/* ###### Private variables ###### */
static conn_step_t conn_step = CONN_STEP_PROVISION;
static bool network_modules_initialized = false;
static bool provisioning_portal_started = false;
static uint8_t wifi_retry_count = 0;
static unsigned long last_wifi_attempt = 0;

/* Registered callbacks. */
static const conn_manager_callbacks_t *callbacks = NULL;

/* ###### Private functions ###### */

/**
 * @brief   Handle WiFi provisioning through captive portal.
 *
 * Checks if WiFi credentials exist. If not, starts the captive portal
 * for user credential input. Transitions to WiFi connection step once
 * credentials are available.
 *
 * @return  void
 */
static void conn_handle_provisioning_step()
{
    char ssid[32] = {0};
    char password[64] = {0};

    int cred_result = credential_storage_load_wifi(ssid, sizeof(ssid), password, sizeof(password));

    if (CRED_STORAGE_OK == cred_result)
    {
        /* Credentials already exist, move to WiFi connection */
        conn_step = CONN_STEP_WIFI;
        return;
    }

    /* No credentials found, start captive portal */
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
        APP_LOGI("Captive portal started. Waiting for user to provide WiFi credentials...");
        return;
    }

    /* Portal is running, check if user provided credentials */
    if (captive_portal_is_configured())
    {
        APP_LOGI("WiFi credentials received and stored");

        if (captive_portal_stop() != CAPTIVE_PORTAL_OK)
        {
            APP_LOGW("Failed to cleanly stop captive portal");
        }

        provisioning_portal_started = false;
        conn_step = CONN_STEP_WIFI;
        return;
    }

    /* Keep running portal and responsiveness while waiting for credentials */
}

/**
 * @brief   Handle WiFi connection.
 *
 * Attempts to connect to WiFi network. Once connected, transitions to
 * module initialization (if first connection) or MQTT connection (if reconnect).
 *
 * @return  void
 */
static void conn_handle_wifi_step()
{
    if (true == wifi_connect())
    {
        // WiFi connected successfully - notify captive portal if it was running
        if (provisioning_portal_started)
        {
            captive_portal_confirm_connection();
        }

        // Reset retry counter on success
        wifi_retry_count = 0;

        if (true == network_modules_initialized)
        {
            /* Reconnection case - go straight to MQTT */
            conn_step = CONN_STEP_MQTT;
        }
        else
        {
            /* Initial connection - need to initialize modules */
            conn_step = CONN_STEP_INIT_MODULES;
        }
    }
    else
    {
        // Connection attempt failed or in progress
        // Check if we're during initial provisioning
        if (provisioning_portal_started)
        {
            unsigned long current_time = millis();

            // Check if enough time has passed since last attempt
            if (current_time - last_wifi_attempt >= WIFI_RETRY_DELAY_MS)
            {
                wifi_retry_count++;
                last_wifi_attempt = current_time;

                APP_LOGW("WiFi connection attempt %d/%d failed", wifi_retry_count, WIFI_MAX_RETRY_ATTEMPTS);

                // If max retries reached, notify captive portal
                if (wifi_retry_count >= WIFI_MAX_RETRY_ATTEMPTS)
                {
                    APP_LOGE("WiFi connection failed after %d attempts", WIFI_MAX_RETRY_ATTEMPTS);
                    captive_portal_notify_connection_failed();
                    wifi_retry_count = 0;            // Reset for next attempt
                    conn_step = CONN_STEP_PROVISION; // Go back to provisioning
                }
            }
        }
    }
    /* else: Keep trying, nothing blocks */
}

/**
 * @brief   Initialize network-dependent modules.
 *
 * Called once after initial WiFi connection. Initializes MQTT and call modules
 * so they can use the WiFi connection.
 *
 * @return  void
 */
static void conn_handle_module_init_step()
{
    if (embedded_broker_is_active())
    {
        embedded_broker_init();
    }

    broker_comm_init();
    call_runtime_init_stream();
    network_modules_initialized = true;
    conn_step = CONN_STEP_MQTT;
}

/**
 * @brief   Handle MQTT broker connection.
 *
 * Attempts to connect to MQTT broker. Once connected, invokes the registered
 * on_connected callback to signal successful connection establishment and
 * transitions to done state.
 *
 * @return  void
 */
static void conn_handle_mqtt_step()
{
    if (true == broker_comm_connect())
    {
        conn_step = CONN_STEP_DONE;
        APP_LOGI("WiFi and MQTT connected");

        /* Inform application that network connection is established */
        if (NULL != callbacks && NULL != callbacks->on_connected)
        {
            callbacks->on_connected();
        }
    }
    /* else: Keep trying, nothing blocks */
}

/* ###### Public functions ###### */

int conn_manager_init()
{
    /* Initialize connection state to PROVISION */
    conn_step = CONN_STEP_PROVISION;
    network_modules_initialized = false;
    provisioning_portal_started = false;

    return CONN_MANAGER_OK;
}

void conn_manager_loop_update()
{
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

    case CONN_STEP_MQTT:
        conn_handle_mqtt_step();
        break;

    case CONN_STEP_DONE:
        /* Connection established, nothing to do */
        break;
    }
}

void conn_manager_watchdog_loop_update()
{
    static bool was_connected = true;
    static bool last_wifi_ok = true;
    static bool last_mqtt_ok = true;
    static unsigned long not_ok_since_ms = 0;
    static unsigned long last_mqtt_reconnect_attempt_ms = 0;

    static const unsigned long WATCHDOG_DEBOUNCE_MS = 1500;

    wl_status_t wifi_status = WiFi.status();
    bool wifi_ok = (wifi_status == WL_CONNECTED);
    bool mqtt_ok = broker_comm_is_connected();

    /* If only MQTT dropped but WiFi is still associated, try to reconnect MQTT in-place.
     * This avoids a full FSM reconnect cycle for transient broker/TCP hiccups.
     */
    if (true == wifi_ok && false == mqtt_ok)
    {
        const unsigned long now_ms = millis();
        static const unsigned long MQTT_RECONNECT_BACKOFF_MS = 2000;

        if (now_ms - last_mqtt_reconnect_attempt_ms >= MQTT_RECONNECT_BACKOFF_MS)
        {
            last_mqtt_reconnect_attempt_ms = now_ms;
            (void)broker_comm_connect();
            mqtt_ok = broker_comm_is_connected();

            if (true == mqtt_ok)
            {
                not_ok_since_ms = 0;
                was_connected = true;
            }
        }
    }

    if (wifi_ok != last_wifi_ok)
    {
        APP_LOGW("Watchdog: WiFi status changed (ok=%d, status=%d)", wifi_ok, (int)wifi_status);
        last_wifi_ok = wifi_ok;
    }

    if (mqtt_ok != last_mqtt_ok)
    {
        APP_LOGW("Watchdog: MQTT status changed (ok=%d)", mqtt_ok);
        last_mqtt_ok = mqtt_ok;
    }

    if (false == wifi_ok || false == mqtt_ok)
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

    if ((false == wifi_ok || false == mqtt_ok) && true == was_connected &&
        (0 != not_ok_since_ms) && (millis() - not_ok_since_ms >= WATCHDOG_DEBOUNCE_MS))
    {
        APP_LOGW("Watchdog: connection lost (wifi_ok=%d mqtt_ok=%d status=%d)", wifi_ok, mqtt_ok, (int)wifi_status);

        /* Inform application that network connection was lost */
        if (NULL != callbacks && NULL != callbacks->on_disconnected)
        {
            callbacks->on_disconnected();
        }

        was_connected = false;
    }

    if (true == wifi_ok && true == mqtt_ok)
    {
        was_connected = true;
    }
}

void conn_manager_reset()
{
    conn_step = CONN_STEP_PROVISION;
    provisioning_portal_started = false;
}

void conn_manager_register_callbacks(const conn_manager_callbacks_t *cb)
{
    callbacks = cb;
}
