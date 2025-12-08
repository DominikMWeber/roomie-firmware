/** @file call.h
 *
 * @brief This module establishes and maintains a call.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#ifndef __CALL_H__
#define __CALL_H__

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
     * @brief   Initializes the hardware for establishing a call.
     *
     * @return  void
     */
    void call_init_hardware();

    /**
     * @brief   Initializes the network functionality for establishing a call.
     *
     * @return  void
     */
    void call_init_network();

    /**
     * @brief   Call this function periodically in the main loop to stream audio data over UDP.
     *
     * @return  void
     */
    void call_loop();

    /**
     * @brief   Call this function periodically in the main loop to indicate an incoming call.
     *
     * @return  void
     */
    void call_incoming_loop();

    /**
     * @brief   Call this function periodically in the main loop to indicate an outgoing call.
     *
     * @return  void
     */
    void call_outgoing_loop();

    /**
     * @brief   Sets and stores the remote IP address within this module.
     *
     * @param[in]   ip  Remote IP address
     *
     * @return  void
     */
    void call_set_remote_ip(IPAddress ip);

    /**
     * @brief   Clears any residual data in the speaker DMA buffer (e.g. after ringing).
     *
     * @return  void
     */
    void call_clear_audio_buffers();

    /**
     * @brief   Flushes any pending packets from the UDP receive buffer.
     *
     * @return  void
     */
    void call_flush_network_buffers();

    /**
     * @brief   Resets both audio file pointers to the start (for incoming/outgoing tones).
     *
     * @return  void
     */
    void call_reset_audio_files();

    /**
     * @brief   Sets the device role to sender (can transmit audio).
     *
     * @return  void
     */
    void call_set_role_sender();

    /**
     * @brief   Sets the device role to receiver (can receive audio).
     *
     * @return  void
     */
    void call_set_role_receiver();

    /**
     * @brief   Performs local loopback test to verify hardware audio chain.
     *          Records audio for 2 seconds, then plays it back through speaker.
     *
     * @return  void
     */
    void call_loopback_test();

    /**
     * @brief   Set push-to-talk state
     *
     *          When active (true), the device transmits audio and mutes playback.
     *          When inactive (false), the device receives audio and enables playback.
     *
     * @param active true to activate PTT (transmit), false to deactivate (receive)
     */
    void call_set_push_to_talk(bool active);

#ifdef __cplusplus
}
#endif

#endif /* __CALL_H__ */
