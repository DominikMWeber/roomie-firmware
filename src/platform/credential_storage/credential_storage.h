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
#define CRED_STORAGE_OK 0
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
    int credential_storage_save_wifi(const char *ssid, const char *password);

    /**
     * @brief   Load WiFi credentials from storage.
     *
     * @param[out] ssid     Buffer for SSID
     * @param[in]  ssid_len Length of ssid buffer
     * @param[out] password Buffer for password
     * @param[in]  pwd_len  Length of password buffer
     *
     * @return  CRED_STORAGE_OK if credentials exist, CRED_STORAGE_ERROR if not
     */
    int credential_storage_load_wifi(char *ssid, size_t ssid_len,
                                     char *password, size_t pwd_len);

    /**
     * @brief   Clear stored WiFi credentials (factory reset).
     *
     * @return  CRED_STORAGE_OK on success, CRED_STORAGE_ERROR on error
     */
    int credential_storage_clear_wifi();

    /**
     * @brief   Save Home Assistant server IP address.
     *
     * @param[in] ha_ip  Home Assistant server IP address
     *
     * @return  CRED_STORAGE_OK on success, CRED_STORAGE_ERROR on error
     */
    int credential_storage_save_ha_ip(const char *ha_ip);

    /**
     * @brief   Load Home Assistant server IP address from storage.
     *
     * @param[out] ha_ip     Buffer for IP address
     * @param[in]  ha_ip_len Length of ha_ip buffer
     *
     * @return  CRED_STORAGE_OK if IP exists, CRED_STORAGE_ERROR if not
     */
    int credential_storage_load_ha_ip(char *ha_ip, size_t ha_ip_len);

    /**
     * @brief   Clear stored Home Assistant server IP.
     *
     * @return  CRED_STORAGE_OK on success, CRED_STORAGE_ERROR on error
     */
    int credential_storage_clear_ha_ip();

    /**
     * @brief   Save MQTT credentials (username, password, server, port).
     *
     * @param[in] user      MQTT username
     * @param[in] password  MQTT password
     * @param[in] server    MQTT broker server (IP or hostname)
     * @param[in] port      MQTT broker port
     *
     * @return  CRED_STORAGE_OK on success, CRED_STORAGE_ERROR on error
     */
    int credential_storage_save_mqtt(const char *user,
                                     const char *password,
                                     const char *server,
                                     int port);

    /**
     * @brief   Load MQTT credentials from storage.
     *
     * @param[out] user     Buffer for username
     * @param[in]  user_len Length of username buffer
     * @param[out] password Buffer for password
     * @param[in]  pwd_len  Length of password buffer
     * @param[out] server   Buffer for server
     * @param[in]  srv_len  Length of server buffer
     * @param[out] port     Pointer to integer, receives port
     *
     * @return  CRED_STORAGE_OK if credentials exist, CRED_STORAGE_ERROR if not
     */
    int credential_storage_load_mqtt(char *user, size_t user_len,
                                     char *password, size_t pwd_len,
                                     char *server, size_t srv_len,
                                     int *port);

    /**
     * @brief   Clear stored MQTT credentials.
     *
     * @return  CRED_STORAGE_OK on success, CRED_STORAGE_ERROR on error
     */
    int credential_storage_clear_mqtt();

    /**
     * @brief   Save device mode ("broker" or "client").
     *
     * @param[in] mode  Device mode string
     *
     * @return  CRED_STORAGE_OK on success, CRED_STORAGE_ERROR on error
     */
    int credential_storage_save_device_mode(const char *mode);

    /**
     * @brief   Load device mode from storage.
     *
     * @param[out] mode     Buffer for mode string
     * @param[in]  mode_len Length of mode buffer
     *
     * @return  CRED_STORAGE_OK if mode exists, CRED_STORAGE_ERROR if not
     */
    int credential_storage_load_device_mode(char *mode, size_t mode_len);

    /**
     * @brief   Save broker device IP address (used by client devices).
     *
     * @param[in] ip  Broker device IP address string
     *
     * @return  CRED_STORAGE_OK on success, CRED_STORAGE_ERROR on error
     */
    int credential_storage_save_broker_ip(const char *ip);

    /**
     * @brief   Load broker device IP address from storage.
     *
     * @param[out] ip     Buffer for IP address
     * @param[in]  ip_len Length of ip buffer
     *
     * @return  CRED_STORAGE_OK if IP exists, CRED_STORAGE_ERROR if not
     */
    int credential_storage_load_broker_ip(char *ip, size_t ip_len);

#ifdef __cplusplus
}
#endif

#endif /* __CREDENTIAL_STORAGE_H__ */
