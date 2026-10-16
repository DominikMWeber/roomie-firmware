/** @file captive_portal.c
 *
 * @brief Implementation of captive portal for WiFi credential provisioning.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */
#include "captive_portal.h"

#include <esp_http_server.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define APP_LOG_TAG "network.captive.portal"
#include "logging/app_log.h"
#include "network/wifi_manager/wifi_manager.h"
#include "platform/credential_storage/credential_storage.h"
#include "portal_html.h"

/* ###### Private defines ###### */
#define AP_SSID_PREFIX "roomie.setup."
#define AP_MAX_CLIENTS 4

/* ###### Private variables ###### */
static httpd_handle_t server = NULL;

// Module state
static bool is_running                    = false;
static bool connection_verified           = false;
static bool connection_failed             = false;
static bool credentials_provided          = false; // user submitted credentials
static bool pending_credentials_available = false; // staged for saving

// WiFi credentials
static char ap_ssid[32]          = {0};
static char pending_ssid[32]     = {0};
static char pending_password[64] = {0};

/* ###### Forward declarations ###### */
static void      captive_portal_extract_str(const char* buf, const char* key,
                                            char* out, size_t out_len);
static esp_err_t captive_portal_handle_root_request(httpd_req_t* req);
static esp_err_t captive_portal_handle_configure_request(httpd_req_t* req);
static esp_err_t captive_portal_handle_status_request(httpd_req_t* req);
static esp_err_t captive_portal_handle_not_found(httpd_req_t* req);
static void      captive_portal_enable_ap_mode();
static void      captive_portal_disable_ap_mode();
static void      captive_portal_clear_pending_credentials();

/* ###### Private functions ###### */

static void captive_portal_clear_pending_credentials()
{
    pending_credentials_available = false;
    pending_ssid[0]               = '\0';
    pending_password[0]           = '\0';
}

/**
 * @brief Extract the value for "key":"..." out of a raw JSON buffer into out.
 *        Leaves out untouched if key isn't found or out is too small.
 */
static void captive_portal_extract_str(const char* buf, const char* key,
                                       char* out, size_t out_len)
{
    const char* start = strstr(buf, key);

    if (start == NULL)
    {
        return;
    }

    start += strlen(key);
    const char* end = strchr(start, '"');

    if (end == NULL)
    {
        return;
    }

    size_t len = (size_t)(end - start);

    if (len < out_len)
    {
        strncpy(out, start, len);
        out[len] = '\0';
    }
}

/**
 * @brief Handle GET requests to root path (serve HTML)
 */
static esp_err_t captive_portal_handle_root_request(httpd_req_t* req)
{
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    httpd_resp_send(req, PORTAL_HTML, HTTPD_RESP_USE_STRLEN);

    return ESP_OK;
}

/**
 * @brief Handle incoming POST requests to /api/configure (stage WiFi
 * credentials). Expected body: {"ssid":"...","password":"..."}
 */
static esp_err_t captive_portal_handle_configure_request(httpd_req_t* req)
{
    char buffer[256] = {0};
    int  total_len   = req->content_len;

    if (total_len >= (int)sizeof(buffer))
    {
        httpd_resp_set_status(req, "400 Bad Request");
        httpd_resp_send(req, "Request too large", HTTPD_RESP_USE_STRLEN);

        return ESP_FAIL;
    }

    int cur_len = 0;

    while (cur_len < total_len)
    {
        int recv_len =
            httpd_req_recv(req, buffer + cur_len, total_len - cur_len);

        if (recv_len <= 0)
        {
            httpd_resp_send_500(req);
            return ESP_FAIL;
        }

        cur_len += recv_len;
    }

    buffer[total_len] = '\0';

    /* Extract ssid and password provided by user in the captive portal. */
    char ssid[32]     = {0};
    char password[64] = {0};

    captive_portal_extract_str(buffer, "\"ssid\":\"", ssid, sizeof(ssid));
    captive_portal_extract_str(buffer, "\"password\":\"", password,
                               sizeof(password));

    if (strlen(ssid) == 0 || strlen(password) == 0)
    {
        httpd_resp_set_status(req, "400 Bad Request");
        httpd_resp_send(req, "Missing ssid or password", HTTPD_RESP_USE_STRLEN);

        return ESP_FAIL;
    }

    strncpy(pending_ssid, ssid, sizeof(pending_ssid) - 1);
    pending_ssid[sizeof(pending_ssid) - 1] = '\0';

    strncpy(pending_password, password, sizeof(pending_password) - 1);
    pending_password[sizeof(pending_password) - 1] = '\0';

    connection_verified = false;
    connection_failed   = false;

    credentials_provided          = true;
    pending_credentials_available = true;

    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, "{\"status\":\"success\"}", HTTPD_RESP_USE_STRLEN);

    APP_LOGI("Received WiFi credentials from captive portal, staged for later "
             "persistence");

    return ESP_OK;
}

/**
 * @brief Handle outgoing GET requests to /api/status (check connection
 * progress)
 */
static esp_err_t captive_portal_handle_status_request(httpd_req_t* req)
{
    httpd_resp_set_type(req, "application/json");

    if (connection_verified == true)
    {
        httpd_resp_send(req, "{\"status\":\"connected\"}",
                        HTTPD_RESP_USE_STRLEN);
    }
    else if (connection_failed == true)
    {
        httpd_resp_send(req, "{\"status\":\"failed\"}", HTTPD_RESP_USE_STRLEN);
    }
    else if (credentials_provided == true)
    {
        httpd_resp_send(req, "{\"status\":\"connecting\"}",
                        HTTPD_RESP_USE_STRLEN);
    }
    else
    {
        httpd_resp_send(req, "{\"status\":\"waiting\"}", HTTPD_RESP_USE_STRLEN);
    }

    return ESP_OK;
}

/**
 * @brief Handle 404 redirects to root (captive portal behavior)
 */
static esp_err_t captive_portal_handle_not_found(httpd_req_t* req)
{
    httpd_resp_set_status(req, "302 Found");
    httpd_resp_set_hdr(req, "Location", "/");
    httpd_resp_send(req, NULL, 0);

    return ESP_OK;
}

/**
 * @brief Enable AP mode and configure WiFi
 */
static void captive_portal_enable_ap_mode()
{
    uint8_t mac[6] = {0};

    if (wifi_get_ap_mac_address(mac) == false)
    {
        APP_LOGE("Failed to read AP MAC address");
        return;
    }

    snprintf(ap_ssid, sizeof(ap_ssid), "%s%02x%02x%02x", AP_SSID_PREFIX, mac[3],
             mac[4], mac[5]);

    if (wifi_start_ap(ap_ssid, 6, AP_MAX_CLIENTS) == false)
    {
        APP_LOGE("Failed to start AP mode");
        return;
    }

    APP_LOGI("AP mode enabled: SSID=%s", ap_ssid);
}

/**
 * @brief Disable AP mode
 */
static void captive_portal_disable_ap_mode()
{
    if (wifi_stop_ap() == true)
    {
        APP_LOGI("AP mode disabled");
    }
}

/* ###### Public functions ###### */

int captive_portal_init()
{
    APP_LOGI("Initializing...");

    is_running           = false;
    credentials_provided = false;
    connection_verified  = false;
    connection_failed    = false;

    captive_portal_clear_pending_credentials();

    return CAPTIVE_PORTAL_OK;
}

int captive_portal_start()
{
    if (is_running == true)
    {
        return CAPTIVE_PORTAL_ALREADY_RUNNING;
    }

    APP_LOGI("Starting captive portal...");

    captive_portal_enable_ap_mode();
    wifi_delay_ms(500);

    httpd_config_t config   = HTTPD_DEFAULT_CONFIG();
    config.stack_size       = 4096;
    config.task_priority    = 5;
    config.max_uri_handlers = 8;

    if (httpd_start(&server, &config) != ESP_OK)
    {
        APP_LOGE("Failed to start HTTP server");
        return CAPTIVE_PORTAL_ERROR;
    }

    httpd_uri_t root_uri = {.uri      = "/",
                            .method   = HTTP_GET,
                            .handler  = captive_portal_handle_root_request,
                            .user_ctx = NULL};
    httpd_register_uri_handler(server, &root_uri);

    httpd_uri_t configure_uri = {.uri    = "/api/configure",
                                 .method = HTTP_POST,
                                 .handler =
                                     captive_portal_handle_configure_request,
                                 .user_ctx = NULL};
    httpd_register_uri_handler(server, &configure_uri);

    httpd_uri_t status_uri = {.uri      = "/api/status",
                              .method   = HTTP_GET,
                              .handler  = captive_portal_handle_status_request,
                              .user_ctx = NULL};
    httpd_register_uri_handler(server, &status_uri);

    httpd_uri_t fallback_uri = {.uri      = "/*",
                                .method   = HTTP_GET,
                                .handler  = captive_portal_handle_not_found,
                                .user_ctx = NULL};
    httpd_register_uri_handler(server, &fallback_uri);

    is_running = true;

    APP_LOGI("HTTP server started on 192.168.4.1");

    return CAPTIVE_PORTAL_OK;
}

bool captive_portal_is_configured() { return connection_verified; }

int captive_portal_stop()
{
    if (is_running == false)
    {
        return CAPTIVE_PORTAL_OK;
    }

    APP_LOGI("Stopping captive portal...");

    if (server != NULL)
    {
        httpd_stop(server);
        server = NULL;
    }

    captive_portal_disable_ap_mode();

    is_running           = false;
    credentials_provided = false;
    connection_verified  = false;
    connection_failed    = false;

    captive_portal_clear_pending_credentials();

    APP_LOGI("Stopped captive portal");

    return CAPTIVE_PORTAL_OK;
}

bool captive_portal_is_running() { return is_running; }

void captive_portal_confirm_connection()
{
    if (pending_credentials_available == true)
    {
        if (credential_storage_save_wifi(pending_ssid, pending_password) !=
            CRED_STORAGE_OK)
        {
            APP_LOGE("Failed to persist WiFi credentials");
        }
        else
        {
            APP_LOGI("Correct WiFi credentials saved to NVS");
            captive_portal_clear_pending_credentials();
        }
    }

    connection_verified = true;
    connection_failed   = false;

    APP_LOGI("WiFi connection confirmed");
}

void captive_portal_reset_connection()
{
    connection_verified  = false;
    credentials_provided = false;
    connection_failed    = false;

    captive_portal_clear_pending_credentials();

    APP_LOGI("Connection reset, portal remains active");
}

void captive_portal_notify_connection_failed()
{
    connection_failed    = true;
    credentials_provided = false;

    captive_portal_clear_pending_credentials();

    APP_LOGW("Connection failed, ready for new credentials");
}

bool captive_portal_get_pending_credentials(char* ssid, size_t ssid_len,
                                            char* password, size_t pwd_len)
{
    if (ssid == NULL || password == NULL || ssid_len == 0U || pwd_len == 0U ||
        pending_credentials_available == false)
    {
        return false;
    }

    if (ssid_len > 0U)
    {
        strncpy(ssid, pending_ssid, ssid_len - 1);
        ssid[ssid_len - 1] = '\0';
    }

    if (pwd_len > 0U)
    {
        strncpy(password, pending_password, pwd_len - 1);
        password[pwd_len - 1] = '\0';
    }

    return true;
}
