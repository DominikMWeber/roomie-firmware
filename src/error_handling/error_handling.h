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
#define CHECK_ERROR(expr, ret_code)                      \
    do                                                   \
    {                                                    \
        int _err = (expr);                               \
        if (_err != 0)                                   \
        {                                                \
            /* Optionally log _err here, or handle it */ \
            return (ret_code);                           \
        }                                                \
    } while (0)

#define CHECK_NULL(ptr)                                          \
    do                                                           \
    {                                                            \
        if ((ptr) == NULL)                                       \
        {                                                        \
            /* TODO: Do something with the error information! */ \
            return -1;                                           \
        }                                                        \
    } while (0)

    /* ###### Public variables and structs ###### */
    typedef enum
    {
        APP_ERROR_NONE = 0,
        APP_ERROR_USER_FEEDBACK_INIT,
        APP_ERROR_USER_INPUT_INIT,
        APP_ERROR_CREDENTIAL_STORAGE_INIT,
        APP_ERROR_CALL_RUNTIME_INIT,
        APP_ERROR_CONN_MANAGER_INIT,

    } app_error_t;

    static inline const char *app_error_to_str(app_error_t error)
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
        default:
        {
            return "Unknown";
        }
        }
    }

    /* ###### Public functions ###### */

#ifdef __cplusplus
}
#endif

#endif /* __ERROR_HANDLING_H__ */

/*** end of file ***/
