/** @file captive_portal.h
 *
 * @brief Captive portal for WiFi credential provisioning.
 *
 * Provides an HTTP-based captive portal that allows users to input WiFi
 * credentials when the device has no stored WiFi configuration. The device
 * enters AP mode, hosts a web server, and redirects all HTTP requests to a
 * credential input form.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */
#ifndef __CAPTIVE_PORTAL_H__
#define __CAPTIVE_PORTAL_H__

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C"
{
#endif

/* ###### Global defines and switches ###### */
#define CAPTIVE_PORTAL_OK              0
#define CAPTIVE_PORTAL_ERROR           -1
#define CAPTIVE_PORTAL_ALREADY_RUNNING -2

    /* ###### Global variables and structs ###### */
    /* ###### Header functions ###### */

    /**
     * @brief   Initialize captive portal module.
     *
     * Must be called once before using other captive portal functions.
     * Initializes internal state but does not start the portal.
     *
     * @return  CAPTIVE_PORTAL_OK on success, CAPTIVE_PORTAL_ERROR on failure
     */
    int captive_portal_init();

    /**
     * @brief   Start the captive portal.
     *
     * Enables AP mode and starts the HTTP web server for credential input.
     * Call this when no WiFi credentials are stored.
     *
     * @return  CAPTIVE_PORTAL_OK on success
     *          CAPTIVE_PORTAL_ERROR on failure
     *          CAPTIVE_PORTAL_ALREADY_RUNNING if portal is already active
     */
    int captive_portal_start();

    /**
     * @brief   Check if credentials have been successfully verified.
     *
     * Returns true only after WiFi connection has been confirmed.
     * This ensures credentials are valid before stopping the portal.
     *
     * @return  true if WiFi connection verified, false otherwise
     */
    bool captive_portal_is_configured();

    /**
     * @brief   Process captive portal events and requests.
     *
     * Must be called periodically from the main loop while the portal is
     * active. Handles HTTP requests and credential submissions.
     *
     * @return  void
     */
    void captive_portal_loop();

    /**
     * @brief   Stop the captive portal and cleanup resources.
     *
     * Disables AP mode and stops the HTTP web server.
     *
     * @return  CAPTIVE_PORTAL_OK on success, CAPTIVE_PORTAL_ERROR on failure
     */
    int captive_portal_stop();

    /**
     * @brief   Get the current status of the captive portal.
     *
     * @return  true if portal is running, false otherwise
     */
    bool captive_portal_is_running();

    /**
     * @brief   Confirm that WiFi connection with provided credentials
     * succeeded.
     *
     * Called by conn_manager after successful WiFi connection to notify
     * the portal that the credentials are valid and the portal can be stopped.
     *
     * @return  void
     */
    void captive_portal_confirm_connection();

    /**
     * @brief   Reset connection verification status.
     *
     * Allows re-configuration if WiFi connection fails or disconnects
     * during the provisioning process.
     *
     * @return  void
     */
    void captive_portal_reset_connection();

    /**
     * @brief   Notify portal that WiFi connection failed.
     *
     * Called by conn_manager after connection timeout or authentication
     * failure. Allows user to re-enter credentials.
     *
     * @return  void
     */
    void captive_portal_notify_connection_failed();

    /**
     * @brief   Retrieve pending credentials submitted through the captive
     * portal.
     *
     * These are used for the next WiFi connection attempt before they are
     * committed to NVS on successful connection.
     *
     * @return  true if pending credentials are available, false otherwise
     */
    bool captive_portal_get_pending_credentials(char* ssid, size_t ssid_len,
                                                char* password, size_t pwd_len);

#ifdef __cplusplus
}
#endif

#endif // __CAPTIVE_PORTAL_H__
