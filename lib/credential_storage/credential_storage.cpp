/** @file credential_storage.c
 *
 * @brief Interface module for storing credentials in NVS (Flash).
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */
#include "credential_storage.h"
#include <Preferences.h>

static Preferences prefs;
// TODO: Improve readability of this module

int credential_storage_init()
{
    // Namespace "roomie" für alle gespeicherten Daten
    bool ok = prefs.begin("roomie", false);
    return ok ? CRED_STORAGE_OK : CRED_STORAGE_ERROR;
}

int credential_storage_save_wifi(const char *ssid, const char *password)
{
    if (!ssid || !password)
        return CRED_STORAGE_ERROR;

    prefs.putString("wifi_ssid", ssid);
    prefs.putString("wifi_pwd", password);
    return CRED_STORAGE_OK;
}

int credential_storage_load_wifi(char *ssid, size_t ssid_len,
                                 char *password, size_t pwd_len)
{
    if (!ssid || !password)
        return CRED_STORAGE_ERROR;

    String s = prefs.getString("wifi_ssid", "");
    String p = prefs.getString("wifi_pwd", "");

    if (s.length() == 0 || p.length() == 0)
        return CRED_STORAGE_ERROR;

    s.toCharArray(ssid, ssid_len);
    p.toCharArray(password, pwd_len);
    return CRED_STORAGE_OK;
}

int credential_storage_clear_wifi()
{
    prefs.remove("wifi_ssid");
    prefs.remove("wifi_pwd");
    return CRED_STORAGE_OK;
}

int credential_storage_save_ha_ip(const char *ha_ip)
{
    if (!ha_ip)
        return CRED_STORAGE_ERROR;

    prefs.putString("ha_ip", ha_ip);
    return CRED_STORAGE_OK;
}

int credential_storage_load_ha_ip(char *ha_ip, size_t ha_ip_len)
{
    if (!ha_ip)
        return CRED_STORAGE_ERROR;

    String ip = prefs.getString("ha_ip", "");

    if (ip.length() == 0)
        return CRED_STORAGE_ERROR;

    ip.toCharArray(ha_ip, ha_ip_len);
    return CRED_STORAGE_OK;
}

int credential_storage_clear_ha_ip()
{
    prefs.remove("ha_ip");
    return CRED_STORAGE_OK;
}

int credential_storage_save_mqtt(const char *user,
                                 const char *password,
                                 const char *server,
                                 int port)
{
    if (!user || !password || !server || port <= 0)
        return CRED_STORAGE_ERROR;

    prefs.putString("mqtt_user", user);
    prefs.putString("mqtt_pwd", password);
    prefs.putString("mqtt_srv", server);
    prefs.putInt("mqtt_port", port);
    return CRED_STORAGE_OK;
}

int credential_storage_load_mqtt(char *user, size_t user_len,
                                 char *password, size_t pwd_len,
                                 char *server, size_t srv_len,
                                 int *port)
{
    if (!user || !password || !server || !port)
        return CRED_STORAGE_ERROR;

    String u = prefs.getString("mqtt_user", "");
    String p = prefs.getString("mqtt_pwd", "");
    String s = prefs.getString("mqtt_srv", "");
    int prt = prefs.getInt("mqtt_port", 0);

    if (u.length() == 0 || p.length() == 0 || s.length() == 0 || prt == 0)
        return CRED_STORAGE_ERROR;

    u.toCharArray(user, user_len);
    p.toCharArray(password, pwd_len);
    s.toCharArray(server, srv_len);
    *port = prt;

    return CRED_STORAGE_OK;
}

int credential_storage_clear_mqtt()
{
    prefs.remove("mqtt_user");
    prefs.remove("mqtt_pwd");
    prefs.remove("mqtt_srv");
    prefs.remove("mqtt_port");
    return CRED_STORAGE_OK;
}