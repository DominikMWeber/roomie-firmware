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
#include "app/fsm/fsm.h"                   // TODO: dependency is wrong here!
#include "error_handling/error_handling.h"
#include "logging/app_log.h"
#include "network/broker_comm/broker_comm.h"
#include "network/captive_portal/captive_portal.h"
#include "network/embedded_broker/embedded_broker.h"
#include "network/wifi_manager/wifi_manager.h"
#include "platform/credential_storage/credential_storage.h"

/* ###### Private defines ###### */

#define WIFI_MAX_RETRY_ATTEMPTS 3
#define WIFI_RETRY_DELAY_MS                                                    \
    6000 // Must be longer than WIFI_CONNECT_TIMEOUT_MS (5s)
#define PORTAL_SHUTDOWN_DELAY_MS                                               \
    8000 // Time for browser to receive connected status before AP goes down

/**
 * @brief Connection sequence steps.
 *
 * Connection order must be: 1. Provisioning, 2. WiFi, 3. Module init, 4.
 * MQTT, 5. Done. This ensures all dependencies are satisfied in the correct
 * order.
 */
typedef enum
{
    CONN_STEP_PROVISION,    ///< Load or provision WiFi credentials
    CONN_STEP_WIFI,         ///< Connect to WiFi network
    CONN_STEP_INIT_MODULES, ///< Initialize network-dependent modules (MQTT,
                            ///< call)
    CONN_STEP_MQTT,         ///< Connect to MQTT broker
    CONN_STEP_DONE          ///< Connection sequence complete

} conn_step_t;

/* ###### Private variables ###### */
static conn_step_t   conn_step                   = CONN_STEP_PROVISION;
static bool          network_modules_initialized = false;
static bool          provisioning_portal_started = false;
static uint8_t       wifi_retry_count            = 0;
static unsigned long last_wifi_attempt           = 0;
static unsigned long portal_connected_at_ms      = 0;

/* Registered callbacks. */
static const conn_manager_callbacks_t* callbacks = NULL;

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
    char ssid[32]     = {0};
    char password[64] = {0};

    int cred_result = credential_storage_load_wifi(ssid, sizeof(ssid), password,
                                                   sizeof(password));

    if (cred_result == CRED_STORAGE_OK)
    {
        /* Credentials exist — advance to WiFi. Portal (if running) is shut
         * down independently by conn_handle_portal_shutdown(). */
        conn_step = CONN_STEP_WIFI;
        return;
    }

    /* No credentials found, start captive portal */
    if (provisioning_portal_started == false)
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

    /* Keep running portal while waiting for credentials */
}

/**
 * @brief   Delayed captive portal shutdown.
 *
 * Called every loop iteration regardless of conn_step. Once the connection
 * is verified, waits PORTAL_SHUTDOWN_DELAY_MS before stopping the portal
 * so the browser has time to poll /api/status and display the connected
 * popup (including broker IP when in broker mode).
 */
static void conn_handle_portal_shutdown()
{
    if (provisioning_portal_started == false)
    {
        return;
    }

    if (captive_portal_is_configured() == false)
    {
        return;
    }

    if (portal_connected_at_ms == 0)
    {
        portal_connected_at_ms = millis();
        APP_LOGI("Connection verified, shutting down portal in %d ms",
                 PORTAL_SHUTDOWN_DELAY_MS);
        return;
    }

    if ((millis() - portal_connected_at_ms) < PORTAL_SHUTDOWN_DELAY_MS)
    {
        return;
    }

    APP_LOGI("Stopping captive portal");

    if (captive_portal_stop() != CAPTIVE_PORTAL_OK)
    {
        APP_LOGW("Failed to cleanly stop captive portal");
    }

    portal_connected_at_ms      = 0;
    provisioning_portal_started = false;
}

/**
 * @brief   Handle WiFi connection.
 *
 * Attempts to connect to WiFi network. Once connected, transitions to
 * module initialization (if first connection) or MQTT connection (if
 * reconnect).
 *
 * @return  void
 */
static void conn_handle_wifi_step()
{
    if (wifi_connect() == true)
    {
        // WiFi connected successfully - notify captive portal if it was running
        if (provisioning_portal_started == true)
        {
            captive_portal_confirm_connection();
        }

        // Reset retry counter on success
        wifi_retry_count = 0;

        if (network_modules_initialized == true)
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
        if (provisioning_portal_started == true)
        {
            unsigned long current_time = millis();

            // Check if enough time has passed since last attempt
            if (current_time - last_wifi_attempt >= WIFI_RETRY_DELAY_MS)
            {
                wifi_retry_count++;
                last_wifi_attempt = current_time;

                APP_LOGW("WiFi connection attempt %d/%d failed",
                         wifi_retry_count, WIFI_MAX_RETRY_ATTEMPTS);

                // If max retries reached, notify captive portal
                if (wifi_retry_count >= WIFI_MAX_RETRY_ATTEMPTS)
                {
                    APP_LOGE("WiFi connection failed after %d attempts",
                             WIFI_MAX_RETRY_ATTEMPTS);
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
    if (embedded_broker_is_active() == true)
    {
        if (embedded_broker_init() == false)
        {
            APP_LOGE("Embedded broker init failed");
            app_set_last_error(APP_ERROR_BROKER_INIT, NULL);
            fsm_event_t evt = {.sig = NON_RECOVERABLE_SIG, .from_local = true};
            fsm_dispatch(&evt);
            return;
        }
    }

    broker_comm_init();

    if (call_runtime_init_stream() != CALL_RUNTIME_OK)
    {
        APP_LOGE("Audio stream init failed");
        app_set_last_error(APP_ERROR_AUDIO_STREAM_INIT, NULL);
        fsm_event_t evt = {.sig = NON_RECOVERABLE_SIG, .from_local = true};
        fsm_dispatch(&evt);
        return;
    }

    network_modules_initialized = true;
    conn_step                   = CONN_STEP_MQTT;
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
    if (broker_comm_connect() == true)
    {
        conn_step = CONN_STEP_DONE;
        APP_LOGI("WiFi and MQTT connected");

        /* Inform application that network connection is established */
        if (callbacks != NULL && callbacks->on_connected != NULL)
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
    conn_handle_portal_shutdown();

    static bool          was_connected                  = true;
    static bool          last_wifi_ok                   = true;
    static bool          last_mqtt_ok                   = true;
    static unsigned long not_ok_since_ms                = 0;
    static unsigned long last_mqtt_reconnect_attempt_ms = 0;

    static const unsigned long WATCHDOG_DEBOUNCE_MS = 1500;

    wl_status_t wifi_status = WiFi.status();
    bool        wifi_ok     = (wifi_status == WL_CONNECTED);
    bool        mqtt_ok     = broker_comm_is_connected();

    /* If only MQTT dropped but WiFi is still associated, try to reconnect MQTT
     * in-place. This avoids a full FSM reconnect cycle for transient broker/TCP
     * hiccups.
     */
    if (wifi_ok == true && mqtt_ok == false)
    {
        const unsigned long        now_ms                    = millis();
        static const unsigned long MQTT_RECONNECT_BACKOFF_MS = 2000;

        if (now_ms - last_mqtt_reconnect_attempt_ms >=
            MQTT_RECONNECT_BACKOFF_MS)
        {
            last_mqtt_reconnect_attempt_ms = now_ms;
            (void)broker_comm_connect();
            mqtt_ok = broker_comm_is_connected();

            if (mqtt_ok == true)
            {
                not_ok_since_ms = 0;
                was_connected   = true;
            }
        }
    }

    if (wifi_ok != last_wifi_ok)
    {
        APP_LOGW("Watchdog: WiFi status changed (ok=%d, status=%d)", wifi_ok,
                 (int)wifi_status);
        last_wifi_ok = wifi_ok;
    }

    if (mqtt_ok != last_mqtt_ok)
    {
        APP_LOGW("Watchdog: MQTT status changed (ok=%d)", mqtt_ok);
        last_mqtt_ok = mqtt_ok;
    }

    if (wifi_ok == false || mqtt_ok == false)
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

    if ((wifi_ok == false || mqtt_ok == false) && was_connected == true &&
        (not_ok_since_ms != 0) &&
        (millis() - not_ok_since_ms >= WATCHDOG_DEBOUNCE_MS))
    {
        APP_LOGW("Watchdog: connection lost (wifi_ok=%d mqtt_ok=%d status=%d)",
                 wifi_ok, mqtt_ok, (int)wifi_status);

        /* Inform application that network connection was lost */
        if (callbacks != NULL && callbacks->on_disconnected != NULL)
        {
            callbacks->on_disconnected();
        }

        was_connected = false;
    }

    if (wifi_ok == true && mqtt_ok == true)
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
