/** @file credential_storage.c
 *
 * @brief Interface module for storing credentials in NVS (Flash).
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */
#include "credential_storage.h"
#define APP_LOG_TAG "platform.credential.storage"
#include "logging/app_log.h"

#include <Preferences.h>

/* ###### Private defines ###### */

/* ###### Private variables ###### */
static Preferences prefs;

/* ###### Private functions ###### */

/* ###### Public functions ###### */

int credential_storage_init()
{
    /* Open NVS namespace used for all Roomie persistent data. */
    bool ok = prefs.begin("roomie", false);

    if (ok == false)
    {
        APP_LOGE("Failed to open NVS namespace: roomie.");
        return CRED_STORAGE_ERROR;
    }

    APP_LOGI("Credential storage initialized.");
    return CRED_STORAGE_OK;
}

int credential_storage_save_wifi(const char *ssid, const char *password)
{
    if (ssid == NULL || password == NULL)
    {
        APP_LOGE("Failed to save Wi-Fi credentials: invalid input pointers.");
        return CRED_STORAGE_ERROR;
    }

    /* Store Wi-Fi credentials. */
    size_t ssid_written = prefs.putString("wifi_ssid", ssid);
    size_t pwd_written = prefs.putString("wifi_pwd", password);

    if (ssid_written == 0U || pwd_written == 0U)
    {
        APP_LOGE("Failed to save Wi-Fi credentials to NVS.");
        return CRED_STORAGE_ERROR;
    }

    return CRED_STORAGE_OK;
}

int credential_storage_load_wifi(char *ssid, size_t ssid_len,
                                 char *password, size_t pwd_len)
{
    if (ssid == NULL || password == NULL || ssid_len == 0U || pwd_len == 0U)
    {
        APP_LOGE("Failed to load Wi-Fi credentials: invalid output buffers.");
        return CRED_STORAGE_ERROR;
    }

    size_t ssid_read = prefs.getString("wifi_ssid", ssid, ssid_len);
    size_t pwd_read = prefs.getString("wifi_pwd", password, pwd_len);

    if (ssid_read == 0U || pwd_read == 0U)
    {
        APP_LOGE("Failed to load Wi-Fi credentials from NVS.");
        return CRED_STORAGE_ERROR;
    }

    return CRED_STORAGE_OK;
}

int credential_storage_clear_wifi()
{
    bool ssid_removed = prefs.remove("wifi_ssid");
    bool pwd_removed = prefs.remove("wifi_pwd");

    if (ssid_removed == false || pwd_removed == false)
    {
        APP_LOGE("Failed to clear Wi-Fi credentials from NVS.");
        return CRED_STORAGE_ERROR;
    }

    return CRED_STORAGE_OK;
}

int credential_storage_save_ha_ip(const char *ha_ip)
{
    if (ha_ip == NULL)
    {
        APP_LOGE("Failed to save Home Assistant IP: invalid input pointer.");
        return CRED_STORAGE_ERROR;
    }

    size_t ha_ip_written = prefs.putString("ha_ip", ha_ip);

    if (ha_ip_written == 0U)
    {
        APP_LOGE("Failed to save Home Assistant IP to NVS.");
        return CRED_STORAGE_ERROR;
    }

    return CRED_STORAGE_OK;
}

int credential_storage_load_ha_ip(char *ha_ip, size_t ha_ip_len)
{
    if (ha_ip == NULL || ha_ip_len == 0U)
    {
        APP_LOGE("Failed to load Home Assistant IP: invalid output buffer.");
        return CRED_STORAGE_ERROR;
    }

    size_t ha_ip_read = prefs.getString("ha_ip", ha_ip, ha_ip_len);

    if (ha_ip_read == 0U)
    {
        APP_LOGE("Failed to load Home Assistant IP from NVS.");
        return CRED_STORAGE_ERROR;
    }

    return CRED_STORAGE_OK;
}

int credential_storage_clear_ha_ip()
{
    bool ha_ip_removed = prefs.remove("ha_ip");

    if (ha_ip_removed == false)
    {
        APP_LOGE("Failed to clear Home Assistant IP from NVS.");
        return CRED_STORAGE_ERROR;
    }

    return CRED_STORAGE_OK;
}

int credential_storage_save_mqtt(const char *user,
                                 const char *password,
                                 const char *server,
                                 int port)
{
    if (user == NULL || password == NULL || server == NULL || port <= 0)
    {
        APP_LOGE("Failed to save MQTT settings: invalid input arguments.");
        return CRED_STORAGE_ERROR;
    }

    /* Store MQTT connection settings. */
    size_t user_written = prefs.putString("mqtt_user", user);
    size_t pwd_written = prefs.putString("mqtt_pwd", password);
    size_t server_written = prefs.putString("mqtt_srv", server);
    size_t port_written = prefs.putInt("mqtt_port", port);

    if (user_written == 0U || pwd_written == 0U || server_written == 0U ||
        port_written == 0U)
    {
        APP_LOGE("Failed to save MQTT settings to NVS.");
        return CRED_STORAGE_ERROR;
    }

    return CRED_STORAGE_OK;
}

int credential_storage_load_mqtt(char *user, size_t user_len,
                                 char *password, size_t pwd_len,
                                 char *server, size_t srv_len,
                                 int *port)
{
    if (user == NULL || password == NULL || server == NULL || port == NULL ||
        user_len == 0U || pwd_len == 0U || srv_len == 0U)
    {
        APP_LOGE("Failed to load MQTT settings: invalid output arguments.");
        return CRED_STORAGE_ERROR;
    }

    size_t user_read = prefs.getString("mqtt_user", user, user_len);
    size_t pwd_read = prefs.getString("mqtt_pwd", password, pwd_len);
    size_t server_read = prefs.getString("mqtt_srv", server, srv_len);
    bool port_key_exists = prefs.isKey("mqtt_port");
    int prt = prefs.getInt("mqtt_port", 0);

    if (user_read == 0U || pwd_read == 0U || server_read == 0U ||
        port_key_exists == false || prt <= 0)
    {
        APP_LOGE("Failed to load MQTT settings from NVS.");
        return CRED_STORAGE_ERROR;
    }

    *port = prt;

    return CRED_STORAGE_OK;
}

int credential_storage_clear_mqtt()
{
    bool user_removed = prefs.remove("mqtt_user");
    bool pwd_removed = prefs.remove("mqtt_pwd");
    bool server_removed = prefs.remove("mqtt_srv");
    bool port_removed = prefs.remove("mqtt_port");

    if (user_removed == false || pwd_removed == false ||
        server_removed == false || port_removed == false)
    {
        APP_LOGE("Failed to clear MQTT settings from NVS.");
        return CRED_STORAGE_ERROR;
    }

    return CRED_STORAGE_OK;
}

int credential_storage_save_device_mode(const char *mode)
{
    if (mode == NULL)
    {
        APP_LOGE("Failed to save device mode: invalid input pointer.");
        return CRED_STORAGE_ERROR;
    }

    size_t written = prefs.putString("dev_mode", mode);

    if (written == 0U)
    {
        APP_LOGE("Failed to save device mode to NVS.");
        return CRED_STORAGE_ERROR;
    }

    return CRED_STORAGE_OK;
}

int credential_storage_load_device_mode(char *mode, size_t mode_len)
{
    if (mode == NULL || mode_len == 0U)
    {
        APP_LOGE("Failed to load device mode: invalid output buffer.");
        return CRED_STORAGE_ERROR;
    }

    size_t read = prefs.getString("dev_mode", mode, mode_len);

    if (read == 0U)
    {
        APP_LOGE("Failed to load device mode from NVS.");
        return CRED_STORAGE_ERROR;
    }

    return CRED_STORAGE_OK;
}

int credential_storage_save_broker_ip(const char *ip)
{
    if (ip == NULL)
    {
        APP_LOGE("Failed to save broker IP: invalid input pointer.");
        return CRED_STORAGE_ERROR;
    }

    size_t written = prefs.putString("broker_ip", ip);

    if (written == 0U)
    {
        APP_LOGE("Failed to save broker IP to NVS.");
        return CRED_STORAGE_ERROR;
    }

    return CRED_STORAGE_OK;
}

int credential_storage_load_broker_ip(char *ip, size_t ip_len)
{
    if (ip == NULL || ip_len == 0U)
    {
        APP_LOGE("Failed to load broker IP: invalid output buffer.");
        return CRED_STORAGE_ERROR;
    }

    size_t read = prefs.getString("broker_ip", ip, ip_len);

    if (read == 0U)
    {
        APP_LOGE("Failed to load broker IP from NVS.");
        return CRED_STORAGE_ERROR;
    }

    return CRED_STORAGE_OK;
}