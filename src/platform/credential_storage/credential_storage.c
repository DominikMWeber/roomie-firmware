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

#include "nvs.h"
#include <stdbool.h>

/* ###### Private defines ###### */
#define CREDENTIAL_STORAGE_NVS_NAMESPACE "roomie"
#define CREDENTIAL_STORAGE_NVS_KEY_SSID  "wifi_ssid"
#define CREDENTIAL_STORAGE_NVS_KEY_PWD   "wifi_pwd"

/* ###### Private functions ###### */

/* ###### Public functions ###### */

int credential_storage_init()
{
    /* Sanity-check that the NVS namespace used for all Roomie persistent
     * data can actually be opened. Not held open -- every other function
     * below opens/closes its own handle, matching fw_update.c's pattern. */
    nvs_handle_t handle;
    if (nvs_open(CREDENTIAL_STORAGE_NVS_NAMESPACE, NVS_READWRITE, &handle) !=
        ESP_OK)
    {
        APP_LOGE("Failed to open NVS namespace: roomie.");
        return CRED_STORAGE_ERROR;
    }
    nvs_close(handle);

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

    nvs_handle_t handle;
    if (nvs_open(CREDENTIAL_STORAGE_NVS_NAMESPACE, NVS_READWRITE, &handle) !=
        ESP_OK)
    {
        APP_LOGE("Failed to save Wi-Fi credentials to NVS.");
        return CRED_STORAGE_ERROR;
    }

    bool ssid_ok =
        nvs_set_str(handle, CREDENTIAL_STORAGE_NVS_KEY_SSID, ssid) == ESP_OK;
    bool pwd_ok =
        nvs_set_str(handle, CREDENTIAL_STORAGE_NVS_KEY_PWD, password) == ESP_OK;
    bool committed = nvs_commit(handle) == ESP_OK;

    nvs_close(handle);

    if (ssid_ok == false || pwd_ok == false || committed == false)
    {
        APP_LOGE("Failed to save Wi-Fi credentials to NVS.");
        return CRED_STORAGE_ERROR;
    }

    return CRED_STORAGE_OK;
}

int credential_storage_has_wifi()
{
    nvs_handle_t handle;
    if (nvs_open(CREDENTIAL_STORAGE_NVS_NAMESPACE, NVS_READONLY, &handle) !=
        ESP_OK)
    {
        return CRED_STORAGE_ERROR;
    }

    /* NULL out_value -> nvs_get_str() just reports whether the key exists
     * (via its return code) without copying anything. */
    size_t ssid_len       = 0;
    size_t pwd_len        = 0;
    bool   ssid_present   = nvs_get_str(handle, CREDENTIAL_STORAGE_NVS_KEY_SSID,
                                        NULL, &ssid_len) == ESP_OK;
    bool password_present = nvs_get_str(handle, CREDENTIAL_STORAGE_NVS_KEY_PWD,
                                        NULL, &pwd_len) == ESP_OK;

    nvs_close(handle);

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

    nvs_handle_t handle;
    if (nvs_open(CREDENTIAL_STORAGE_NVS_NAMESPACE, NVS_READONLY, &handle) !=
        ESP_OK)
    {
        APP_LOGE("Failed to load Wi-Fi credentials from NVS.");
        return CRED_STORAGE_ERROR;
    }

    /* ssid_len/pwd_len are in/out for nvs_get_str(): caller's buffer
     * capacity in, actual bytes written (incl. NUL) out. */
    bool ssid_ok = nvs_get_str(handle, CREDENTIAL_STORAGE_NVS_KEY_SSID, ssid,
                               &ssid_len) == ESP_OK;
    bool pwd_ok  = nvs_get_str(handle, CREDENTIAL_STORAGE_NVS_KEY_PWD, password,
                               &pwd_len) == ESP_OK;

    nvs_close(handle);

    if (ssid_ok == false || pwd_ok == false)
    {
        APP_LOGE("Failed to load Wi-Fi credentials from NVS.");
        return CRED_STORAGE_ERROR;
    }

    return CRED_STORAGE_OK;
}

int credential_storage_clear_wifi()
{
    nvs_handle_t handle;
    if (nvs_open(CREDENTIAL_STORAGE_NVS_NAMESPACE, NVS_READWRITE, &handle) !=
        ESP_OK)
    {
        APP_LOGE("Failed to clear Wi-Fi credentials from NVS.");
        return CRED_STORAGE_ERROR;
    }

    bool ssid_removed =
        nvs_erase_key(handle, CREDENTIAL_STORAGE_NVS_KEY_SSID) == ESP_OK;
    bool pwd_removed =
        nvs_erase_key(handle, CREDENTIAL_STORAGE_NVS_KEY_PWD) == ESP_OK;
    bool committed = nvs_commit(handle) == ESP_OK;

    nvs_close(handle);

    if (ssid_removed == false || pwd_removed == false || committed == false)
    {
        APP_LOGE("Failed to clear Wi-Fi credentials from NVS.");
        return CRED_STORAGE_ERROR;
    }

    return CRED_STORAGE_OK;
}
