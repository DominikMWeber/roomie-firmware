/** @file conn_manager.cpp
 *
 * @brief Implementation of connection state management.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

/* ###### Includes ###### */
#include "conn_manager.h"
//
#include <Arduino.h>
#include <WiFi.h>
#include <stdbool.h>
// Library includes
#include "../lib/credential_storage/credential_storage.h"
#include "../lib/captive_portal/captive_portal.h"
// Application includes
#include "call_session/call_session.h"
#include "wifi_manager/wifi_manager.h"
#include "mqtt/mqtt.h"

/* ###### Private defines ###### */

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

/* Callback pointers for connection events */
static conn_on_connected_cb_t on_connected_cb = NULL;
static conn_on_disconnected_cb_t on_disconnected_cb = NULL;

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
        Serial.println("[CONN_MGR] No WiFi credentials found. Starting captive portal...");

        if (captive_portal_init() != CAPTIVE_PORTAL_OK)
        {
            Serial.println("[CONN_MGR] ERROR: Failed to initialize captive portal!");
            return;
        }

        if (captive_portal_start() != CAPTIVE_PORTAL_OK)
        {
            Serial.println("[CONN_MGR] ERROR: Failed to start captive portal!");
            return;
        }

        provisioning_portal_started = true;
        Serial.println("[CONN_MGR] Captive portal started. Waiting for user to provide WiFi credentials...");
        return;
    }

    /* Portal is running, check if user provided credentials */
    if (captive_portal_is_configured())
    {
        Serial.println("[CONN_MGR] WiFi credentials received and stored.");

        if (captive_portal_stop() != CAPTIVE_PORTAL_OK)
        {
            Serial.println("[CONN_MGR] WARNING: Failed to cleanly stop captive portal.");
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
    mqtt_init_network();
    call_session_init_network();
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
    if (true == mqtt_connect())
    {
        conn_step = CONN_STEP_DONE;
        Serial.println("[CONN_MGR] WiFi and MQTT connected.");

        /* Inform application that network connection is established */
        if (NULL != on_connected_cb)
        {
            on_connected_cb();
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

void conn_manager_loop()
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

void conn_manager_watchdog()
{
    static bool was_connected = true;

    bool wifi_ok = (WiFi.status() == WL_CONNECTED);
    bool mqtt_ok = mqtt_is_connected();

    if ((false == wifi_ok || false == mqtt_ok) && true == was_connected)
    {
        /* Inform application that network connection was lost */
        if (NULL != on_disconnected_cb)
        {
            on_disconnected_cb();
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

int conn_manager_register_on_connected(conn_on_connected_cb_t cb)
{
    on_connected_cb = cb;
    return CONN_MANAGER_OK;
}

int conn_manager_register_on_disconnected(conn_on_disconnected_cb_t cb)
{
    on_disconnected_cb = cb;
    return CONN_MANAGER_OK;
}
