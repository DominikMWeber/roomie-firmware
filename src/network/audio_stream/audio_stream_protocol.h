/** @file audio_stream_protocol.h
 *
 * @brief Wire-format constants for the audio stream UDP protocol.
 */
#ifndef __AUDIO_STREAM_PROTOCOL_H__
#define __AUDIO_STREAM_PROTOCOL_H__

#include <stdint.h>

#include "platform/audio_pipeline/audio_frame.h"

/* ###### Protocol versions ###### */

/* v1: UDP payload is raw PCM16 samples only (no header, version is implicit).
 */
#define AUDIO_STREAM_PROTOCOL_VERSION_V1 1

/* v2: UDP payload starts with a small header (magic/version/flags/seq), then
 * PCM16 samples. */
#define AUDIO_STREAM_PROTOCOL_VERSION_V2 2

/* Current protocol version emitted/accepted by TX/RX. */
#define AUDIO_STREAM_PROTOCOL_VERSION AUDIO_STREAM_PROTOCOL_VERSION_V2

/* ###### Sizes ###### */

/* v1 payload size: raw PCM16 samples only. */
#define AUDIO_STREAM_UDP_PAYLOAD_BYTES_V1                                      \
    (AUDIO_FRAME_SAMPLES * sizeof(int16_t))

/* Backwards-compatible alias (used by v1 implementation today). */
#define AUDIO_STREAM_UDP_PAYLOAD_BYTES AUDIO_STREAM_UDP_PAYLOAD_BYTES_V1

/* ###### v2 header layout ###### */

/*
 * v2 header is fixed-size and precedes the PCM16 samples.
 *
 * Byte layout:
 * - magic[0..1] : ASCII marker ("RM") to reject unrelated traffic
 * - version     : protocol version (2)
 * - flags       : reserved
 * - seq         : sender frame index (little-endian on ESP32)
 */
typedef struct __attribute__((packed))
{
    uint8_t magic[2]; /* Must be {'R','M'} for v2 packets. */
    uint8_t version;  /* Protocol version, must be
                         AUDIO_STREAM_PROTOCOL_VERSION_V2. */
    uint8_t  flags;   /* Reserved for future use (0 for now). */
    uint32_t seq;     /* Sender frame index (increments per UDP audio frame). */

} audio_stream_v2_header_t;

#define AUDIO_STREAM_V2_MAGIC_0 ((uint8_t)'R')
#define AUDIO_STREAM_V2_MAGIC_1 ((uint8_t)'M')

#define AUDIO_STREAM_UDP_HEADER_BYTES_V2                                       \
    ((uint16_t)sizeof(audio_stream_v2_header_t))
#define AUDIO_STREAM_UDP_PACKET_BYTES_V2                                       \
    (AUDIO_STREAM_UDP_HEADER_BYTES_V2 + AUDIO_STREAM_UDP_PAYLOAD_BYTES_V1)

/* Active (current) wire-format sizes. */
#define AUDIO_STREAM_UDP_HEADER_BYTES AUDIO_STREAM_UDP_HEADER_BYTES_V2
#define AUDIO_STREAM_UDP_PACKET_BYTES AUDIO_STREAM_UDP_PACKET_BYTES_V2

_Static_assert(sizeof(audio_stream_v2_header_t) == 8,
               "audio_stream_v2_header_t must be 8 bytes");

#endif /* __AUDIO_STREAM_PROTOCOL_H__ */
