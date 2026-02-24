/** @file call_runtime.h
 *
 * @brief This module establishes and maintains a call.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#ifndef __CALL_RUNTIME_H__
#define __CALL_RUNTIME_H__

#include <WiFi.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C"
{
#endif

    /* ###### Global defines and switches ###### */

    /* ###### Global variables and structs ###### */

    /* ###### Header functions ###### */
    /**
     * @brief   Initializes the hardware for a call.
     *
     * @return  void
     */
    void call_runtime_init_hardware();

    /**
     * @brief   Initializes the stream functionality for a call.
     *
     * @return  void
     */
    void call_runtime_init_stream();

    /**
     * @brief   Call this function periodically in the main loop to stream audio data over the network.
     *
     * @return  void
     */
    void call_runtime_stream_loop();

    /**
     * @brief   Call this function periodically in the main loop to expose an incoming call.
     *
     * @return  void
     */
    void call_runtime_incoming_loop();

    /**
     * @brief   Call this function periodically in the main loop to expose an outgoing call.
     *
     * @return  void
     */
    void call_runtime_outgoing_loop();

    /**
     * @brief   Sets and stores the remote IP address within this module.
     *
     * @param[in]   ip  Remote IP address
     *
     * @return  void
     */
    void call_runtime_set_remote_ip(IPAddress ip);

    /**
     * @brief   Clears any residual data in the speaker DMA buffer (e.g. after ringing).
     *
     * @return  void
     */
    void call_runtime_clear_audio_buffers();

    /**
     * @brief   Flushes any pending packets from the UDP receive buffer.
     *
     * @return  void
     */
    void call_runtime_flush_network_buffers();

    /**
     * @brief   Resets both audio file pointers to the start (for incoming/outgoing tones).
     *
     * @return  void
     */
    void call_runtime_reset_audio_files();

    /**
     * @brief   Sets the device role to sender (can transmit audio).
     *
     * @return  void
     */
    void call_runtime_set_role_sender();

    /**
     * @brief   Sets the device role to receiver (can receive audio).
     *
     * @return  void
     */
    void call_runtime_set_role_receiver();

#ifdef __cplusplus
}
#endif

#endif /* __CALL_RUNTIME_H__ */
