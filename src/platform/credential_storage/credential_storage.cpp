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

int credential_storage_save_wifi(const char* ssid, const char* password)
{
    if (ssid == NULL || password == NULL)
    {
        APP_LOGE("Failed to save Wi-Fi credentials: invalid input pointers.");
        return CRED_STORAGE_ERROR;
    }

    /* Store Wi-Fi credentials. */
    size_t ssid_written = prefs.putString("wifi_ssid", ssid);
    size_t pwd_written  = prefs.putString("wifi_pwd", password);

    if (ssid_written == 0U || pwd_written == 0U)
    {
        APP_LOGE("Failed to save Wi-Fi credentials to NVS.");
        return CRED_STORAGE_ERROR;
    }

    return CRED_STORAGE_OK;
}

int credential_storage_has_wifi()
{
    bool ssid_present     = prefs.isKey("wifi_ssid");
    bool password_present = prefs.isKey("wifi_pwd");

    if (ssid_present == false || password_present == false)
    {
        return CRED_STORAGE_ERROR;
    }

    return CRED_STORAGE_OK;
}

int credential_storage_load_wifi(char* ssid, size_t ssid_len, char* password,
                                 size_t pwd_len)
{
    if (ssid == NULL || password == NULL || ssid_len == 0U || pwd_len == 0U)
    {
        APP_LOGE("Failed to load Wi-Fi credentials: invalid output buffers.");
        return CRED_STORAGE_ERROR;
    }

    size_t ssid_read = prefs.getString("wifi_ssid", ssid, ssid_len);
    size_t pwd_read  = prefs.getString("wifi_pwd", password, pwd_len);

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
    bool pwd_removed  = prefs.remove("wifi_pwd");

    if (ssid_removed == false || pwd_removed == false)
    {
        APP_LOGE("Failed to clear Wi-Fi credentials from NVS.");
        return CRED_STORAGE_ERROR;
    }

    return CRED_STORAGE_OK;
}
