/** @file captive_portal.h
 *
 * @brief Captive portal for WiFi credential provisioning.
 *
 * Provides an HTTP-based captive portal that allows users to input WiFi credentials
 * when the device has no stored WiFi configuration. The device enters AP mode,
 * hosts a web server, and redirects all HTTP requests to a credential input form.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */
#ifndef __CAPTIVE_PORTAL_H__
#define __CAPTIVE_PORTAL_H__

#include <stdbool.h>

#ifdef __cplusplus
extern "C"
{
#endif

/* ###### Global defines and switches ###### */
#define CAPTIVE_PORTAL_OK 0
#define CAPTIVE_PORTAL_ERROR -1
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
     * @brief   Check if credentials have been successfully provided via portal.
     *
     * When true is returned, the WiFi credentials have been saved to storage
     * and the device is ready to connect to WiFi.
     *
     * @return  true if credentials have been provided, false otherwise
     */
    bool captive_portal_is_configured();

    /**
     * @brief   Process captive portal events and requests.
     *
     * Must be called periodically from the main loop while the portal is active.
     * Handles HTTP requests and credential submissions.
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

#ifdef __cplusplus
}
#endif

#endif // __CAPTIVE_PORTAL_H__
