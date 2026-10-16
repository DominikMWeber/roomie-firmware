/** @file wifi_manager.c
 *
 * @brief Implements WiFi connection management for Roomie firmware.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#include "wifi_manager.h"
#include <string.h>

#include <esp_event.h>
#include <esp_mac.h>
#include <esp_netif.h>
#include <esp_timer.h>
#include <esp_wifi.h>
#include <esp_wifi_default.h>

#define APP_LOG_TAG "network.wifi.manager"
#include "logging/app_log.h"
#include "network/captive_portal/captive_portal.h"
#include "platform/credential_storage/credential_storage.h"

static bool         wifi_started  = false;
static bool         sta_connected = false;
static bool         initialized   = false;
static esp_netif_t* sta_netif     = NULL;

static void wifi_wait_ms_internal(uint32_t ms)
{
    int64_t start_us  = esp_timer_get_time();
    int64_t target_us = start_us + (int64_t)ms * 1000LL;

    while (esp_timer_get_time() < target_us)
    {
        /* Busy wait until the requested delay has elapsed. */
    }
}

static void wifi_event_handler(void* arg, esp_event_base_t event_base,
                               int32_t event_id, void* event_data)
{
    (void)arg;

    if (event_base == WIFI_EVENT)
    {
        if (event_id == WIFI_EVENT_STA_DISCONNECTED)
        {
            wifi_event_sta_disconnected_t* disconnected =
                (wifi_event_sta_disconnected_t*)event_data;
            sta_connected = false;
            APP_LOGW("WiFi STA disconnected (reason=%d)", disconnected->reason);
        }
        else if (event_id == WIFI_EVENT_STA_CONNECTED)
        {
            APP_LOGI("WiFi STA connected to AP");
        }
    }
    else if (event_base == IP_EVENT)
    {
        if (event_id == IP_EVENT_STA_GOT_IP)
        {
            ip_event_got_ip_t* got_ip = (ip_event_got_ip_t*)event_data;
            sta_connected             = true;
            APP_LOGI("WiFi STA got IP: " IPSTR, IP2STR(&got_ip->ip_info.ip));
        }
    }
}

/* Lazy, idempotent, one-time setup -- mirrors how Arduino's WiFi object used
 * to initialize itself implicitly on first use (netif/event loop/driver
 * init), since nothing in this codebase currently calls an explicit WiFi
 * init function anywhere. */
static void wifi_manager_init_once(void)
{
    if (initialized == true)
    {
        return;
    }

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    sta_netif = esp_netif_create_default_wifi_sta();
    esp_netif_create_default_wifi_ap();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID,
                                               &wifi_event_handler, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP,
                                               &wifi_event_handler, NULL));

    /* Equivalent of WiFi.persistent(false) -- credential_storage already
     * persists what's needed deliberately, don't duplicate it in WiFi's own
     * NVS blob. */
    esp_wifi_set_storage(WIFI_STORAGE_RAM);
    /* Equivalent of WiFi.setSleep(false). */
    esp_wifi_set_ps(WIFI_PS_NONE);

    initialized = true;
}

bool wifi_connect()
{
    static bool    connection_started = false;
    static int64_t start_time_us      = 0;

    wifi_manager_init_once();

    // Already connected
    if (wifi_is_connected() == true)
    {
        connection_started = false;
        APP_LOGI("WiFi connected");
        return true;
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

            if (credential_storage_load_wifi(ssid, sizeof(ssid), password,
                                             sizeof(password)) !=
                CRED_STORAGE_OK)
            {
                APP_LOGE("Failed to load stored WiFi credentials");
                return false;
            }
        }

        /* Use AP+STA if an AP is already running (captive portal), so the
         * portal HTTP server stays reachable during WiFi connection.
         * Check both WIFI_MODE_AP and WIFI_MODE_APSTA to handle retries
         * correctly. */
        wifi_mode_t current_mode = WIFI_MODE_NULL;
        if (wifi_started == true)
        {
            esp_wifi_get_mode(&current_mode);
        }
        wifi_mode_t mode =
            (current_mode == WIFI_MODE_AP || current_mode == WIFI_MODE_APSTA)
                ? WIFI_MODE_APSTA
                : WIFI_MODE_STA;

        esp_wifi_set_mode(mode);

        wifi_config_t sta_config = {0};
        strncpy((char*)sta_config.sta.ssid, ssid,
                sizeof(sta_config.sta.ssid) - 1);
        strncpy((char*)sta_config.sta.password, password,
                sizeof(sta_config.sta.password) - 1);
        esp_wifi_set_config(WIFI_IF_STA, &sta_config);

        if (wifi_started == true)
        {
            esp_wifi_disconnect();
        }

        wifi_wait_ms_internal(100);

        if (wifi_started == false)
        {
            ESP_ERROR_CHECK(esp_wifi_start());
            wifi_started = true;
        }

        esp_wifi_connect();
        APP_LOGI("WiFi connecting to SSID: %s", ssid);
        connection_started = true;
        start_time_us      = esp_timer_get_time(); // Record when we started
    }

    return false;
}

int wifi_get_status() { return sta_connected ? 1 : 0; }

bool wifi_is_connected() { return sta_connected; }

void wifi_disconnect()
{
    if (wifi_started == true)
    {
        esp_wifi_disconnect();
    }
    APP_LOGI("WiFi disconnected");
}

bool wifi_start_ap(const char* ssid, uint8_t channel, uint8_t max_clients)
{
    if (ssid == NULL || ssid[0] == '\0')
    {
        return false;
    }

    wifi_manager_init_once();

    wifi_config_t ap_config = {0};
    strncpy((char*)ap_config.ap.ssid, ssid, sizeof(ap_config.ap.ssid) - 1);

    ap_config.ap.ssid_len        = (uint8_t)strlen(ssid);
    ap_config.ap.channel         = channel;
    ap_config.ap.max_connection  = max_clients;
    ap_config.ap.authmode        = WIFI_AUTH_OPEN;
    ap_config.ap.beacon_interval = 100;

    if (wifi_started == true)
    {
        esp_wifi_disconnect();
    }
    wifi_wait_ms_internal(100);
    esp_wifi_set_mode(WIFI_MODE_AP);

    if (esp_wifi_set_config(WIFI_IF_AP, &ap_config) != ESP_OK)
    {
        APP_LOGE("Failed to configure AP mode");
        return false;
    }

    if (wifi_started == false)
    {
        if (esp_wifi_start() != ESP_OK)
        {
            APP_LOGE("Failed to start WiFi driver for AP mode");
            return false;
        }
        wifi_started = true;
    }

    return true;
}

bool wifi_stop_ap()
{
    esp_wifi_set_mode(WIFI_MODE_STA);
    return true;
}

bool wifi_get_ap_mac_address(uint8_t mac_out[6])
{
    if (mac_out == NULL)
    {
        return false;
    }

    wifi_manager_init_once();

    if (esp_wifi_get_mac(WIFI_IF_AP, mac_out) == ESP_OK)
    {
        return true;
    }

    uint8_t   fallback_mac[6] = {0};
    esp_err_t err             = esp_read_mac(fallback_mac, ESP_MAC_WIFI_SOFTAP);

    if (err == ESP_OK)
    {
        memcpy(mac_out, fallback_mac, sizeof(fallback_mac));
        return true;
    }

    return false;
}

void wifi_delay_ms(uint32_t ms) { wifi_wait_ms_internal(ms); }

uint32_t wifi_get_local_ip()
{
    if (sta_netif == NULL)
    {
        return 0;
    }

    esp_netif_ip_info_t ip_info;
    if (esp_netif_get_ip_info(sta_netif, &ip_info) != ESP_OK)
    {
        return 0;
    }

    return ip_info.ip.addr;
}
