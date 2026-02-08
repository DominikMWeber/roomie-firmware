/** @file audio_stream_protocol.h
 *
 * @brief Wire-format constants for the audio stream UDP protocol.
 */
#ifndef __AUDIO_STREAM_PROTOCOL_H__
#define __AUDIO_STREAM_PROTOCOL_H__

#include <stdint.h>

#include "platform/audio_pipeline/audio_frame.h"

/*
 * Protocol version for the UDP audio stream wire format.
 *
 * v1: UDP payload is raw PCM16 samples only (no header and no version checking, v1 is implicit).
 */
#define AUDIO_STREAM_PROTOCOL_VERSION 1

/* UDP payload size for protocol v1 (raw PCM16 samples). */
#define AUDIO_STREAM_UDP_PAYLOAD_BYTES (AUDIO_FRAME_SAMPLES * sizeof(int16_t))

#endif /* __AUDIO_STREAM_PROTOCOL_H__ */
