/** @file audio_stream.h
 *
 * @brief UDP audio streaming helper.
 *
 * Handles bidirectional half-duplex PCM streaming over UDP, reading
 * microphone frames via `audio_io` and writing speaker frames.
 */
#ifndef __AUDIO_STREAM_H__
#define __AUDIO_STREAM_H__

#include <WiFi.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C"
{
#endif

/* ###### Global defines and switches ###### */
#define AUDIO_STREAM_OK 0
#define AUDIO_STREAM_ERROR -1

    /**
     * @brief Initialize UDP socket for audio streaming.
     * @return AUDIO_STREAM_OK on success, AUDIO_STREAM_ERROR otherwise.
     */
    int audio_stream_init();

    /**
     * @brief Set remote peer IP for outgoing UDP packets.
     */
    void audio_stream_set_remote_ip(IPAddress ip);

    /**
     * @brief Flush UDP buffer and flush RX and TF audio frame FIFOs.
     */
    void audio_stream_flush_all();

    /**
     * @brief Set device role to sender (transmit mic audio).
     */
    void audio_stream_set_role_sender();

    /**
     * @brief Set device role to receiver (play incoming audio).
     */
    void audio_stream_set_role_receiver();

    /**
     * @brief Periodic streaming loop; call from main/session loop.
     */
    void audio_stream_loop();

#ifdef __cplusplus
}
#endif

#endif /* __AUDIO_STREAM_H__ */
