/** @file call.h
 *
 * @brief This module establishes a call.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#ifndef __CALL_H__
#define __CALL_H__

#include <WiFi.h>

#ifdef __cplusplus
extern "C"
{
#endif

    /* ###### Global defines and switches ###### */

    /* ###### Global variables and structs ###### */

    /* ###### Header functions ###### */
    void call_init();

    void call_loop();

    void call_incoming_loop();

    void call_outgoing_loop();

    void call_set_remote_ip(IPAddress ip);

#ifdef __cplusplus
}
#endif

#endif /* __CALL_H__ */
