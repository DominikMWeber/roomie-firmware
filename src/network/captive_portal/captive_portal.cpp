/** @file captive_portal.cpp
 *
 * @brief Implementation of captive portal for WiFi credential provisioning.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */
#include "captive_portal.h"

#include <Arduino.h>
#include <WiFi.h>
#include <esp_http_server.h>
#include <esp_wifi.h>
#include <lwip/sockets.h>
#include <nvs.h>
#include <cstring>

#include "portal_html.h"
#include "platform/credential_storage/credential_storage.h"

/* ###### Private defines ###### */
#define AP_SSID_PREFIX "roomie.setup."
#define AP_MAX_CLIENTS 4

/* ###### Private variables ###### */
static httpd_handle_t server = nullptr;
static bool is_running = false;
static bool credentials_provided = false;
static bool connection_verified = false;
static bool connection_failed = false;
static char ap_ssid[32]      = {0};
static char saved_mode[16]   = {0};

/* ###### Forward declarations ###### */
static esp_err_t handle_root_request(httpd_req_t *req);
static esp_err_t handle_configure_request(httpd_req_t *req);
static esp_err_t handle_status_request(httpd_req_t *req);
static esp_err_t handle_not_found(httpd_req_t *req);
static void enable_ap_mode();
static void disable_ap_mode();

/* ###### Private functions ###### */

/**
 * @brief Handle GET requests to root path (serve HTML)
 */
static esp_err_t handle_root_request(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    httpd_resp_send(req, PORTAL_HTML, HTTPD_RESP_USE_STRLEN);
    return ESP_OK;
}

/**
 * @brief Handle POST requests to /api/configure (save credentials)
 */
static esp_err_t handle_configure_request(httpd_req_t *req)
{
    char buffer[512] = {0};
    int total_len = req->content_len;

    // Read request body
    int cur_len = 0;
    while (cur_len < total_len)
    {
        int recv_len = httpd_req_recv(req, buffer + cur_len, total_len - cur_len);
        if (recv_len <= 0)
        {
            httpd_resp_send_500(req);
            return ESP_FAIL;
        }
        cur_len += recv_len;
    }
    buffer[total_len] = '\0';

    // Parse JSON fields: ssid, password, device_mode, broker_ip
    // Expected format: {"ssid":"...","password":"...","device_mode":"broker|client","broker_ip":"x.x.x.x"}
    char ssid[32] = {0};
    char password[64] = {0};
    char device_mode[16] = {0};
    char broker_ip[16] = {0};

    auto extract_str = [](const char *buf, const char *key, char *out, size_t out_len)
    {
        const char *start = strstr(buf, key);
        if (start == nullptr) { return; }
        start += strlen(key);
        const char *end = strchr(start, '"');
        if (end == nullptr) { return; }
        size_t len = (size_t)(end - start);
        if (len < out_len)
        {
            strncpy(out, start, len);
            out[len] = '\0';
        }
    };

    extract_str(buffer, "\"ssid\":\"",        ssid,        sizeof(ssid));
    extract_str(buffer, "\"password\":\"",    password,    sizeof(password));
    extract_str(buffer, "\"device_mode\":\"", device_mode, sizeof(device_mode));
    extract_str(buffer, "\"broker_ip\":\"",   broker_ip,   sizeof(broker_ip));

    bool is_broker = (strncmp(device_mode, "broker", sizeof(device_mode)) == 0);

    // Validate: ssid + password always required; broker_ip required for client mode.
    if (strlen(ssid) == 0 || strlen(password) == 0 || strlen(device_mode) == 0 ||
        (!is_broker && strlen(broker_ip) == 0))
    {
        httpd_resp_set_status(req, "400 Bad Request");
        httpd_resp_send(req, "Invalid or missing fields", HTTPD_RESP_USE_STRLEN);
        return ESP_FAIL;
    }

    // Save to NVS
    int result      = credential_storage_save_wifi(ssid, password);
    int mode_result = credential_storage_save_device_mode(device_mode);
    int ip_result   = is_broker ? CRED_STORAGE_OK
                                : credential_storage_save_broker_ip(broker_ip);

    if (result == 0 && mode_result == 0 && ip_result == 0) // CRED_STORAGE_OK
    {
        strncpy(saved_mode, device_mode, sizeof(saved_mode) - 1);
        credentials_provided = true;
        // Do NOT set connection_verified here - wait for conn_manager to confirm
        httpd_resp_set_type(req, "application/json");
        httpd_resp_send(req, "{\"status\":\"success\",\"message\":\"Connecting...\"}", HTTPD_RESP_USE_STRLEN);
        Serial.println("[CAPTIVE_PORTAL] Credentials saved, waiting for connection verification...");
        return ESP_OK;
    }
    else
    {
        httpd_resp_set_status(req, "500 Internal Server Error");
        httpd_resp_send(req, "{\"status\":\"error\"}", HTTPD_RESP_USE_STRLEN);
        Serial.println("[CAPTIVE_PORTAL] Failed to save credentials");
        return ESP_FAIL;
    }
}

/**
 * @brief Handle GET requests to /api/status (check connection progress)
 */
static esp_err_t handle_status_request(httpd_req_t *req)
{
    httpd_resp_set_type(req, "application/json");

    if (connection_verified)
    {
        char buf[96];
        String ip = WiFi.localIP().toString();
        snprintf(buf, sizeof(buf),
                 "{\"status\":\"connected\",\"device_mode\":\"%s\",\"ip\":\"%s\"}",
                 saved_mode, ip.c_str());
        httpd_resp_send(req, buf, HTTPD_RESP_USE_STRLEN);
    }
    else if (connection_failed)
    {
        httpd_resp_send(req, "{\"status\":\"failed\"}", HTTPD_RESP_USE_STRLEN);
    }
    else if (credentials_provided)
    {
        httpd_resp_send(req, "{\"status\":\"connecting\"}", HTTPD_RESP_USE_STRLEN);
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
static esp_err_t handle_not_found(httpd_req_t *req)
{
    // Redirect all unknown requests to root
    httpd_resp_set_status(req, "302 Found");
    httpd_resp_set_hdr(req, "Location", "/");
    httpd_resp_send(req, nullptr, 0);
    return ESP_OK;
}

/**
 * @brief Enable AP mode and configure WiFi
 */
static void enable_ap_mode()
{
    // Generate unique SSID using last 3 bytes of MAC address
    uint8_t mac[6];
    esp_wifi_get_mac(WIFI_IF_AP, mac);
    snprintf(ap_ssid, sizeof(ap_ssid), "%s%02x%02x%02x",
             AP_SSID_PREFIX, mac[3], mac[4], mac[5]);

    wifi_config_t ap_config = {};
    strncpy((char *)ap_config.ap.ssid, ap_ssid, sizeof(ap_config.ap.ssid) - 1);

    ap_config.ap.ssid_len = strlen(ap_ssid);
    ap_config.ap.channel = 6;
    ap_config.ap.max_connection = AP_MAX_CLIENTS;
    ap_config.ap.authmode = WIFI_AUTH_OPEN;
    ap_config.ap.beacon_interval = 100;

    WiFi.disconnect();
    delay(100);
    WiFi.mode(WIFI_AP);
    esp_wifi_set_config(WIFI_IF_AP, &ap_config);
    WiFi.enableAP(true);

    Serial.printf("[CAPTIVE_PORTAL] AP mode enabled: SSID=%s\n", ap_ssid);
}

/**
 * @brief Disable AP mode
 */
static void disable_ap_mode()
{
    WiFi.mode(WIFI_STA);
    Serial.println("[CAPTIVE_PORTAL] AP mode disabled");
}

/* ###### Public functions ###### */

int captive_portal_init()
{
    Serial.println("[CAPTIVE_PORTAL] Initializing...");
    is_running = false;
    credentials_provided = false;
    return CAPTIVE_PORTAL_OK;
}

int captive_portal_start()
{
    if (is_running)
    {
        return CAPTIVE_PORTAL_ALREADY_RUNNING;
    }

    Serial.println("[CAPTIVE_PORTAL] Starting...");

    // Enable AP mode
    enable_ap_mode();
    delay(500);

    // Start HTTP server
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.stack_size = 4096;
    config.task_priority = 5;

    if (httpd_start(&server, &config) != ESP_OK)
    {
        Serial.println("[CAPTIVE_PORTAL] Failed to start HTTP server");
        return CAPTIVE_PORTAL_ERROR;
    }

    // Register URI handlers
    httpd_uri_t root_uri = {
        .uri = "/",
        .method = HTTP_GET,
        .handler = handle_root_request,
        .user_ctx = nullptr};
    httpd_register_uri_handler(server, &root_uri);

    httpd_uri_t configure_uri = {
        .uri = "/api/configure",
        .method = HTTP_POST,
        .handler = handle_configure_request,
        .user_ctx = nullptr};
    httpd_register_uri_handler(server, &configure_uri);

    httpd_uri_t status_uri = {
        .uri = "/api/status",
        .method = HTTP_GET,
        .handler = handle_status_request,
        .user_ctx = nullptr};
    httpd_register_uri_handler(server, &status_uri);

    httpd_uri_t fallback_uri = {
        .uri = "/*",
        .method = HTTP_GET,
        .handler = handle_not_found,
        .user_ctx = nullptr};
    httpd_register_uri_handler(server, &fallback_uri);

    is_running = true;
    Serial.println("[CAPTIVE_PORTAL] HTTP server started on 192.168.4.1");
    return CAPTIVE_PORTAL_OK;
}

bool captive_portal_is_configured()
{
    return connection_verified;
}

void captive_portal_loop()
{
    // ESP-IDF HTTP server runs in background task, no polling needed
    // But we can add status checks here if needed
}

int captive_portal_stop()
{
    if (!is_running)
    {
        return CAPTIVE_PORTAL_OK;
    }

    Serial.println("[CAPTIVE_PORTAL] Stopping...");

    if (server != nullptr)
    {
        httpd_stop(server);
        server = nullptr;
    }

    disable_ap_mode();
    is_running = false;
    credentials_provided = false;
    connection_verified = false;
    connection_failed = false;

    Serial.println("[CAPTIVE_PORTAL] Stopped");
    return CAPTIVE_PORTAL_OK;
}

bool captive_portal_is_running()
{
    return is_running;
}

void captive_portal_confirm_connection()
{
    connection_verified = true;
    Serial.println("[CAPTIVE_PORTAL] WiFi connection confirmed");
}

void captive_portal_reset_connection()
{
    connection_verified = false;
    credentials_provided = false;
    connection_failed = false;
    Serial.println("[CAPTIVE_PORTAL] Connection reset, portal remains active");
}

void captive_portal_notify_connection_failed()
{
    connection_failed = true;
    credentials_provided = false;
    Serial.println("[CAPTIVE_PORTAL] Connection failed, ready for new credentials");
}
