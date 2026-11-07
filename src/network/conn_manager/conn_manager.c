/** @file conn_manager.cpp
 *
 * @brief Implementation of connection state management.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

/* ###### Includes ###### */
#include "conn_manager.h"
#include <esp_timer.h>
#include <stdbool.h>
#include <stdint.h>

#define APP_LOG_TAG "network.conn.manager"
#include "logging/app_log.h"
#include "network/captive_portal/captive_portal.h"
#include "network/coap_comm/coap_comm.h"
#include "network/wifi_manager/wifi_manager.h"
#include "platform/credential_storage/credential_storage.h"

/* ###### Private defines ###### */

#define WIFI_MAX_RETRY_ATTEMPTS 3
#define WIFI_RETRY_DELAY_MS                                                    \
    6000 /* Must be longer than WIFI_CONNECT_TIMEOUT_MS (5s) */
#define PORTAL_SHUTDOWN_DELAY_MS                                               \
    5000 /* Time for browser to read success popup before AP shuts down */

/**
 * @brief Connection sequence steps.
 *
 * Connection order: Provisioning -> WiFi -> NetworkModuleInit -> Done.
 */
typedef enum
{
    CONN_STEP_0_PROVISION,            ///< Load or provision WiFi credentials
    CONN_STEP_1_WIFI,                 ///< Connect to WiFi network
    CONN_STEP_2_INIT_NETWORK_MODULES, ///< Initialize network-dependent modules
    CONN_STEP_3_DONE                  ///< Connection sequence complete

} conn_step_t;

/* ###### Private variables ###### */
static conn_step_t conn_step                   = CONN_STEP_0_PROVISION;
static bool        network_modules_initialized = false;
static bool        provisioning_portal_started = false;
static uint8_t     wifi_retry_count            = 0;
static uint32_t    last_wifi_attempt           = 0;
static uint32_t    portal_connected_at_ms      = 0;

/* Registered callbacks. */
static const conn_manager_callbacks_t* callbacks = NULL;

/* ###### Private functions ###### */

static uint32_t conn_manager_now_ms()
{
    return (uint32_t)(esp_timer_get_time() / 1000ULL);
}

/**
 * @brief   Handle WiFi provisioning through captive portal.
 */
static void conn_manager_handle_provisioning_step()
{
    char ssid[32]     = {0};
    char password[64] = {0};

    bool has_pending_credentials = captive_portal_get_pending_credentials(
        ssid, sizeof(ssid), password, sizeof(password));

    if (has_pending_credentials == true ||
        credential_storage_has_wifi() == CRED_STORAGE_OK)
    {
        /* Continue to the WiFi connection step once credentials are either
         * pending from the portal or already persisted in NVS.
         * Credentials are only stored in NVS after a successful connection.
         */
        conn_step         = CONN_STEP_1_WIFI;
        last_wifi_attempt = 0U;
        return;
    }

    /* If no credentials have been stored yet and provisioning portal not
    started: Start captive portal. Since this function is called in a loop, it
    will only start once. */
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
}

/**
 * @brief   Handle WiFi connection.
 *
 * On first connect advances to module init; on reconnect fires on_connected
 * directly since modules are already initialized.
 */
static void conn_manager_handle_wifi_step()
{
    bool wifi_connected = wifi_connect();

    if (wifi_connected == true)
    {
        wifi_retry_count = 0;

        if (provisioning_portal_started == true)
        {
            captive_portal_confirm_connection();

            /* Save the time when the connection is confirmed to shut down the
             * captive portal after shutdown delay, see
             * conn_manager_handle_portal_shutdown(). */
            portal_connected_at_ms = conn_manager_now_ms();
        }

        /* This is only true for a reconnect. */
        if (network_modules_initialized == true)
        {
            APP_LOGI("WiFi reconnected");
            coap_comm_connect();
            conn_step = CONN_STEP_3_DONE;

            if (callbacks != NULL && callbacks->on_connected != NULL)
            {
                callbacks->on_connected();
            }
        }
        else
        {
            conn_step = CONN_STEP_2_INIT_NETWORK_MODULES;
        }
    }
    else
    {
        /* If WiFi is not connected (yet), retry for WIFI_MAX_RETRY_ATTEMPTS
        times. If that fails, go back to provisioning without storing WiFi
        credentials. */
        if (provisioning_portal_started == true)
        {
            uint32_t current_time = conn_manager_now_ms();

            if (last_wifi_attempt == 0U)
            {
                last_wifi_attempt = current_time;
                return;
            }

            if (current_time - last_wifi_attempt >= WIFI_RETRY_DELAY_MS)
            {
                wifi_retry_count++;
                last_wifi_attempt = current_time;

                APP_LOGW("WiFi attempt %d/%d timed out", wifi_retry_count,
                         WIFI_MAX_RETRY_ATTEMPTS);

                if (wifi_retry_count >= WIFI_MAX_RETRY_ATTEMPTS)
                {
                    APP_LOGE("WiFi connection failed after %d attempts",
                             WIFI_MAX_RETRY_ATTEMPTS);

                    captive_portal_notify_connection_failed();
                    wifi_retry_count = 0;
                    conn_step        = CONN_STEP_0_PROVISION;
                }
            }
        }
        /* else: Reconnect, triggered by watchdog. Try connected for an
         * indefinite period. */
    }
}

/**
 * @brief   Initialize network-dependent modules.
 *
 * Called once after initial WiFi connection.
 */
// TODO: check error handling for module init (CoAP, etc.)
static void conn_manager_handle_network_module_init_step()
{
    coap_comm_init();
    coap_comm_connect();

    /* Initialize call runtime via callback since it's on the application layer
     * and this module should not call higher layers directly. */
    if (callbacks != NULL && callbacks->on_init_call_runtime != NULL)
    {
        callbacks->on_init_call_runtime();
    }

    network_modules_initialized = true;
    conn_step                   = CONN_STEP_3_DONE;

    APP_LOGI("Network modules initialized");

    if (callbacks != NULL && callbacks->on_connected != NULL)
    {
        callbacks->on_connected();
    }
}

/**
 * @brief   Stop the captive portal after a short delay once the connection is
 *          confirmed. Called every loop tick; exits early if not applicable.
 */
static void conn_manager_handle_portal_shutdown()
{
    if (portal_connected_at_ms == 0 || captive_portal_is_running() == false)
    {
        return;
    }

    if (conn_manager_now_ms() - portal_connected_at_ms >=
        PORTAL_SHUTDOWN_DELAY_MS)
    {
        APP_LOGI("Stopping captive portal");

        captive_portal_stop();
        provisioning_portal_started = false;
        portal_connected_at_ms      = 0;
    }
}

/* ###### Public functions ###### */

void conn_manager_init()
{
    conn_step                   = CONN_STEP_0_PROVISION;
    network_modules_initialized = false;
    provisioning_portal_started = false;
}

void conn_manager_loop_update()
{
    /* Close captive portal after shutdown delay. Actually, this call is not
     * strictly necessary here since the device will move to the ready state
     * shortly and then conn_manager_watchdog_loop_update will handle it. */
    conn_manager_handle_portal_shutdown();

    switch (conn_step)
    {
    case CONN_STEP_0_PROVISION:
        conn_manager_handle_provisioning_step();
        break;

    case CONN_STEP_1_WIFI:
        conn_manager_handle_wifi_step();
        break;

    case CONN_STEP_2_INIT_NETWORK_MODULES:
        conn_manager_handle_network_module_init_step();
        break;

    case CONN_STEP_3_DONE:
        /* Nothing to do here. */
        break;
    }
}

void conn_manager_wifi_watchdog_loop_update()
{
    /* Close captive portal after shutdown delay. */
    conn_manager_handle_portal_shutdown();

    static bool     was_connected   = true;
    static bool     last_wifi_ok    = true;
    static uint32_t not_ok_since_ms = 0;

    static const unsigned long WATCHDOG_DEBOUNCE_MS = 1500;

    int  wifi_status = wifi_get_status();
    bool wifi_ok     = wifi_is_connected();

    if (wifi_ok != last_wifi_ok)
    {
        APP_LOGW("Watchdog: WiFi status changed (ok=%d, status=%d)", wifi_ok,
                 (int)wifi_status);

        last_wifi_ok = wifi_ok;
    }

    if (wifi_ok == false)
    {
        if (not_ok_since_ms == 0)
        {
            not_ok_since_ms = conn_manager_now_ms();
        }
    }
    else
    {
        not_ok_since_ms = 0;
    }

    if (wifi_ok == false && was_connected == true && not_ok_since_ms != 0 &&
        conn_manager_now_ms() - not_ok_since_ms >= WATCHDOG_DEBOUNCE_MS)
    {
        APP_LOGW("Watchdog: WiFi connection lost (status=%d)",
                 (int)wifi_status);

        if (callbacks != NULL && callbacks->on_disconnected != NULL)
        {
            callbacks->on_disconnected();
        }

        was_connected = false;
    }

    if (wifi_ok == true)
    {
        was_connected = true;
    }
}

void conn_manager_reset()
{
    conn_step                   = CONN_STEP_0_PROVISION;
    provisioning_portal_started = false;
}

void conn_manager_register_callbacks(const conn_manager_callbacks_t* cb)
{
    callbacks = cb;
}
