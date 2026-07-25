/** @file error_handling.h
 *
 * @brief Application error handling for the Intercom firmware.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#ifndef __ERROR_HANDLING_H__
#define __ERROR_HANDLING_H__

/* ###### Includes ###### */

#ifdef __cplusplus
extern "C"
{
#endif

    /* ###### Public defines ###### */
    /* ###### Public variables and structs ###### */
    typedef enum
    {
        APP_ERROR_NONE = 0,
        APP_ERROR_USER_FEEDBACK_INIT,
        APP_ERROR_USER_INPUT_INIT,
        APP_ERROR_CREDENTIAL_STORAGE_INIT,
        APP_ERROR_CALL_RUNTIME_INIT,
        APP_ERROR_CONN_MANAGER_INIT,
        APP_ERROR_BROKER_INIT,
        APP_ERROR_AUDIO_STREAM_INIT,
        APP_ERROR_AUDIO_PLAYBACK_RUNTIME,

    } app_error_t;

    typedef struct
    {
        app_error_t code;
        const char* detail; ///< Optional static string (e.g. esp_err_to_name
                            ///< output), may be NULL

    } app_last_error_t;

    static inline const char* app_error_to_str(app_error_t error)
    {
        switch (error)
        {
        case APP_ERROR_NONE:
        {
            return "None";
        }
        case APP_ERROR_USER_FEEDBACK_INIT:
        {
            return "User Feedback Init";
        }
        case APP_ERROR_USER_INPUT_INIT:
        {
            return "User Input Init";
        }
        case APP_ERROR_CREDENTIAL_STORAGE_INIT:
        {
            return "Credential Storage Init";
        }
        case APP_ERROR_CALL_RUNTIME_INIT:
        {
            return "Call Runtime Init";
        }
        case APP_ERROR_CONN_MANAGER_INIT:
        {
            return "Connection Manager Init";
        }
        case APP_ERROR_BROKER_INIT:
        {
            return "Embedded Broker Init";
        }
        case APP_ERROR_AUDIO_STREAM_INIT:
        {
            return "Audio Stream Init";
        }
        case APP_ERROR_AUDIO_PLAYBACK_RUNTIME:
        {
            return "Audio Playback Runtime";
        }
        default:
        {
            return "Unknown";
        }
        }
    }

    /* ###### Public functions ###### */

    /**
     * @brief Store the last application error.
     *
     * @param code   Error code from app_error_t.
     * @param detail Optional detail string (must be a string literal or
     *               have static lifetime). Pass NULL if not needed.
     */
    void app_set_last_error(app_error_t code, const char* detail);

    /**
     * @brief Retrieve the last stored application error.
     *
     * @return app_last_error_t with code APP_ERROR_NONE if no error has been
     * set.
     */
    app_last_error_t app_get_last_error(void);

#ifdef __cplusplus
}
#endif

#endif /* __ERROR_HANDLING_H__ */

/*** end of file ***/
