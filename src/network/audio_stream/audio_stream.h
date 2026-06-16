/** @file audio_stream.h
 *
 * @brief Half-duplex UDP PCM audio stream API (sender/receiver).
 *
 * @details
 * Provides a small streaming interface for real-time audio over UDP.
 * The module supports two roles:
 * - Sender: capture microphone audio frames and transmit them.
 * - Receiver: receive audio frames, buffer to smooth jitter, and play them out.
 *
 * The wire format is defined in `audio_stream_protocol.h` (protocol v2 header + one PCM frame per datagram).
 * A per-frame sequence number is transported in the packet header to detect missing frames.
 */
#ifndef __AUDIO_STREAM_H__
#define __AUDIO_STREAM_H__

#include <stdbool.h>
#include <stdint.h>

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
    void audio_stream_set_remote_ip(uint32_t ip);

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
