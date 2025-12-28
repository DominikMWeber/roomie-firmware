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

/* ###### Public functions ###### */

#endif /* __ERROR_HANDLING_H__ */

/*** end of file ***/
