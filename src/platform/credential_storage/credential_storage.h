/** @file credential_storage.h
 *
 * @brief Interface module for storing credentials in NVS (Flash).
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */
#ifndef __CREDENTIAL_STORAGE_H__
#define __CREDENTIAL_STORAGE_H__

#include <stddef.h>

#ifdef __cplusplus
extern "C"
{
#endif

/* ###### Global defines and switches ###### */
#define CRED_STORAGE_OK    0
#define CRED_STORAGE_ERROR -1

    /* ###### Global variables and structs ###### */
    /* ###### Header functions ###### */

    /**
     * @brief   Initialize credential storage (e.g. open NVS).
     *
     * @return  CRED_STORAGE_OK on success, CRED_STORAGE_ERROR on error
     */
    int credential_storage_init();

    /**
     * @brief   Save WiFi credentials (SSID + password).
     *
     * @param[in] ssid      WiFi SSID
     * @param[in] password  WiFi password
     *
     * @return  CRED_STORAGE_OK on success, CRED_STORAGE_ERROR on error
     */
    int credential_storage_save_wifi(const char* ssid, const char* password);

    /**
     * @brief   Check whether WiFi credentials are already available in storage.
     *
     * @return  CRED_STORAGE_OK if usable credentials are present,
     *          CRED_STORAGE_ERROR otherwise
     */
    int credential_storage_has_wifi();

    /**
     * @brief   Load WiFi credentials from storage.
     *
     * This function assumes credentials already exist in NVS. Use
     * credential_storage_has_wifi() to check for availability before calling
     * it.
     *
     * @param[out] ssid     Buffer for SSID
     * @param[in]  ssid_len Length of ssid buffer
     * @param[out] password Buffer for password
     * @param[in]  pwd_len  Length of password buffer
     *
     * @return  CRED_STORAGE_OK if credentials were loaded successfully,
     *          CRED_STORAGE_ERROR if they are missing or could not be read
     */
    int credential_storage_load_wifi(char* ssid, size_t ssid_len,
                                     char* password, size_t pwd_len);

    /**
     * @brief   Clear stored WiFi credentials (factory reset).
     *
     * @return  CRED_STORAGE_OK on success, CRED_STORAGE_ERROR on error
     */
    int credential_storage_clear_wifi();

#ifdef __cplusplus
}
#endif

#endif /* __CREDENTIAL_STORAGE_H__ */
