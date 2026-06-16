/** @file audio_stream.cpp
 *
 * @brief Half-duplex UDP PCM audio stream (sender/receiver).
 *
 * @details
 * Implements a small real-time audio pipeline on top of UDP:
 * - Sender role: reads PCM frames from the microphone
 * (`audio_io_read_frame()`), buffers them in a FIFO, and transmits one UDP
 * datagram per audio frame.
 * - Receiver role: parses incoming datagrams, buffers frames in an RX FIFO, and
 * plays them out on a tick.
 *
 * Packet format: protocol v2 (see `audio_stream_protocol.h`) with a fixed
 * header (magic/version/flags/seq) followed by one PCM frame payload. The `seq`
 * value is assigned when frames are created (mic or generated silence on
 * underrun). Gaps in received `seq` indicate missing frames anywhere between
 * capture and playback.
 *
 * Configuration: UDP port is provided by `peripheral_config.h`.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */
#include "audio_stream.h"
#include "audio_stream_protocol.h"
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include <string.h>
// Logging includes
#define APP_LOG_TAG "network.audiostream"
#include "logging/app_log.h"
// Application includes
#include "peripheral_config.h"
#include "platform/audio_io/audio_io.h"
#include "platform/audio_pipeline/audio_frame.h"
#include "platform/audio_pipeline/audio_frame_fifo.h"
#include "platform/audio_pipeline/audio_tick.h"

/* WiFI UDP */
static WiFiUDP   udp;
static const int UDP_PORT = AUDIO_STREAM_UDP_PORT;
/* Active call peer IP used for outgoing UDP packets. */
static IPAddress active_call_remote_ip;

/* Half-duplex sender / receiver role management */
static volatile bool role_sender = false;

/* Tick catch-up policy */
#define AUDIO_STREAM_TICK_MAX_DUE    8
#define AUDIO_STREAM_TICK_SOFT_LIMIT 2
#define AUDIO_STREAM_TICK_HARD_LIMIT 6

/* ###### RX playback buffering/timing ###### */
#define AUDIO_STREAM_RX_FIFO_CAPACITY_FRAMES                                   \
    12 // maximum number of audio frames in the RX FIFO
#define AUDIO_STREAM_RX_PREFILL_FRAMES                                         \
    3 // at least prefill the RX FIFO by this amount to counteract WiFi jitter

static audio_frame_t      rx_fifo_storage[AUDIO_STREAM_RX_FIFO_CAPACITY_FRAMES];
static audio_frame_fifo_t rx_fifo;
static audio_tick_t       rx_tick;
static bool               rx_initialized = false;
static bool               write_frame_error_latched =
    false; // latched error state for write_frame errors to avoid log spamming
static bool     rx_started   = false;
static uint32_t rx_seq       = 0;
static bool     rx_seq_valid = false;

/* ###### TX FIFO ADC buffering/timing (16 kHz) ###### */
#define AUDIO_STREAM_TX_FIFO_CAPACITY_FRAMES                                   \
    8 // NOTE: No prefilling needed for TX, since we want to send as fast as
      // possible; we assume there is no jitter in reading out sensor values
static audio_frame_t      tx_fifo_storage[AUDIO_STREAM_TX_FIFO_CAPACITY_FRAMES];
static audio_frame_fifo_t tx_fifo;
static audio_tick_t       tx_tick;
static bool               tx_initialized = false;
static uint32_t           tx_seq         = 0;
/* NOTE on tx_seq:
tx_seq counts every audio frame created on the sender side (mic frames pushed
into the TX FIFO + generated silence frames on FIFO underrun). It does not count
frames that were dropped/overwritten in the FIFO or any extra “send attempts”
beyond those created frames. By doing this, the receiver can detect
dropped/missing frames in the end-to-end pipeline (e.g., TX FIFO drops, network
loss, RX FIFO drops) by observing gaps in seq. */

/* ###### Private functions ###### */

static void _audio_stream_udp_drain_current_packet(int packet_size)
{
    uint8_t dump[128];

    int remaining = packet_size;
    while (remaining > 0)
    {
        int chunk = remaining;
        if (chunk > (int)sizeof(dump))
        {
            chunk = (int)sizeof(dump);
        }

        const int bytes_read = udp.read((char*)dump, chunk);
        if (bytes_read <= 0)
        {
            break;
        }

        remaining -= bytes_read;
    }
}
/**
 * @brief Initialize RX FIFO buffer and initialize audio tick for RX. Do
 * nothing, if already initialized.
 */
static void _audio_stream_rx_init_once()
{
    if (rx_initialized == true)
    {
        return;
    }

    audio_frame_fifo_init(
        &rx_fifo, rx_fifo_storage, AUDIO_STREAM_RX_FIFO_CAPACITY_FRAMES,
        AUDIO_FRAME_FIFO_OVERFLOW_OVERWRITE_OLDEST); // minimize latency, don't
                                                     // use old frames on
                                                     // overflow

    audio_tick_init(&rx_tick, (uint32_t)AUDIO_FRAME_PERIOD_MS * 1000U);
    audio_tick_reset(&rx_tick, get_audio_tick_now_us());

    rx_started     = false;
    rx_seq         = 0;
    rx_seq_valid   = false;
    rx_initialized = true;
}

/**
 * @brief Initialize RX FIFO buffer + audio tick. Clear RX FIFO buffer.
 */
static void _audio_stream_rx_reset()
{
    _audio_stream_rx_init_once();
    audio_frame_fifo_clear(&rx_fifo);
    rx_started   = false;
    rx_seq       = 0;
    rx_seq_valid = false;

    audio_tick_reset(&rx_tick, get_audio_tick_now_us());
}

/**
 * @brief Initialize TX FIFO buffer and initialize audio tick for TX. Do
 * nothing, if already initialized.
 */
static void _audio_stream_tx_init_once()
{
    if (tx_initialized == true)
    {
        return;
    }

    audio_frame_fifo_init(
        &tx_fifo, tx_fifo_storage, AUDIO_STREAM_TX_FIFO_CAPACITY_FRAMES,
        AUDIO_FRAME_FIFO_OVERFLOW_OVERWRITE_OLDEST); // minimize latency, don't
                                                     // use old frames on
                                                     // overflow

    audio_tick_init(&tx_tick, (uint32_t)AUDIO_FRAME_PERIOD_MS * 1000U);
    audio_tick_reset(&tx_tick, get_audio_tick_now_us());

    tx_seq         = 0;
    tx_initialized = true;
}

/**
 * @brief Initialize TX FIFO buffer + audio tick. Clear TX FIFO buffer.
 */
static void _audio_stream_tx_reset()
{
    _audio_stream_tx_init_once();
    audio_frame_fifo_clear(&tx_fifo);

    tx_seq = 0;

    audio_tick_reset(&tx_tick, get_audio_tick_now_us());
}

/**
 * @brief Flush UDP buffers + reset RX FIFO buffer.
 */
static void _audio_stream_flush_rx()
{
    int packet_size = udp.parsePacket();

    while (packet_size > 0)
    {
        _audio_stream_udp_drain_current_packet(packet_size);

        packet_size = udp.parsePacket();
    }

    _audio_stream_rx_reset();
}

/**
 * @brief Reset TX FIFO buffer.
 */
static void _audio_stream_flush_tx() { _audio_stream_tx_reset(); }

/* ###### Public functions ###### */

int audio_stream_init()
{
    if (udp.begin(UDP_PORT) == 0)
    {
        APP_LOGE("Failed to bind UDP socket on port %d", UDP_PORT);
        return AUDIO_STREAM_ERROR;
    }

    _audio_stream_rx_init_once();
    _audio_stream_tx_init_once();
    return AUDIO_STREAM_OK;
}

void audio_stream_set_remote_ip(uint32_t ip)
{
    active_call_remote_ip = IPAddress(ip);

    const String remote_ip_str = active_call_remote_ip.toString();
    APP_LOGI("Remote IP Address set to: %s", remote_ip_str.c_str());
}

void audio_stream_flush_all()
{
    _audio_stream_flush_rx(); // Drains UDP buffer, flushes RX FIFO and resets
                              // RX state
    _audio_stream_flush_tx(); // Flushes TX FIFO and resets TX state
}

void audio_stream_set_role_sender()
{
    role_sender = true; // Flushing FIFO buffers is done in call_session
    write_frame_error_latched = false;
}

void audio_stream_set_role_receiver()
{
    role_sender = false; // Flushing FIFO buffers is done in call_session
    write_frame_error_latched = false;
}

void audio_stream_loop()
{
    static int16_t silence[AUDIO_FRAME_SAMPLES] = {0};
    static int16_t mic_udp_buffer[AUDIO_FRAME_SAMPLES];

    /* ============== ROLE: SENDER ============== */
    if (role_sender == true)
    {
        /* Start with fresh TX buffer when role switched to sender. */
        _audio_stream_tx_init_once();

        if (audio_io_read_frame(mic_udp_buffer) == AUDIO_IO_OK)
        {
            audio_frame_t frame_in_fifo_tx;

            /* Directly copy samples from mic buffer to audio frame since they
             * have the same sample rate. */
            memcpy(frame_in_fifo_tx.samples, mic_udp_buffer,
                   sizeof(frame_in_fifo_tx.samples));
            frame_in_fifo_tx.seq = tx_seq;
            tx_seq++; // sequence number counts the audio frames, not samples.

            audio_frame_fifo_push(&tx_fifo, &frame_in_fifo_tx);
        }
        // else: Failed to read audio frame -> no frame will be pushed to the TX
        // FIFO.

        /* Check if we are late transmitting audio frames. */
        const uint64_t now_us = get_audio_tick_now_us();
        uint16_t       due    = get_audio_tick_due(
            &tx_tick, now_us,
            AUDIO_STREAM_TICK_MAX_DUE); // keeps due ticks measured in audio
                                        // frames, not as time unit (µs).

        if (due > AUDIO_STREAM_TICK_HARD_LIMIT)
        {
            /* Large stall: reset schedule and buffer to recover quickly. */
            _audio_stream_tx_reset();
            due = 0;
        }
        else if (due > AUDIO_STREAM_TICK_SOFT_LIMIT)
        {
            /* We are behind: drop old frames to keep latency bounded. */
            uint16_t to_drop = (uint16_t)(due - 1);

            /* Drop all until there is only one remaining frame in the buffer.
             */
            while (to_drop > 0)
            {
                audio_frame_t drop; // dummy buffer

                if (audio_frame_fifo_pop(&tx_fifo, &drop) !=
                    AUDIO_FRAME_FIFO_OK)
                {
                    break;
                }
                to_drop--;
            }
            due = 1;
        }

        /* Send all audio frames in the TX FIFO per WiFi/UDP. */
        while (due > 0)
        {
            if (active_call_remote_ip !=
                IPAddress()) // if active call peer IP is set
            {
                audio_frame_t frame_out_fifo_tx;

                audio_stream_v2_header_t header;
                header.magic[0] = AUDIO_STREAM_V2_MAGIC_0;
                header.magic[1] = AUDIO_STREAM_V2_MAGIC_1;
                header.version  = (uint8_t)AUDIO_STREAM_PROTOCOL_VERSION_V2;
                header.flags    = 0;

                if (audio_frame_fifo_pop(&tx_fifo, &frame_out_fifo_tx) !=
                    AUDIO_FRAME_FIFO_OK)
                {
                    /* If there are no frames in the FIFO, create a silence
                     * frame and advance tx_seq. */
                    memcpy(frame_out_fifo_tx.samples, silence,
                           sizeof(frame_out_fifo_tx.samples));

                    frame_out_fifo_tx.seq = tx_seq;
                    tx_seq++;
                }

                header.seq = frame_out_fifo_tx.seq;

                /* Blocking (at least briefly) WiFi/UDP sending. */
                udp.beginPacket(active_call_remote_ip, UDP_PORT);
                udp.write((const uint8_t*)&header, sizeof(header));
                udp.write((uint8_t*)frame_out_fifo_tx.samples,
                          sizeof(frame_out_fifo_tx.samples));
                udp.endPacket();
                // TODO: check return codes of UDP for dropped frames
            }

            if (audio_io_write_frame(silence) != AUDIO_IO_OK)
            {
                if (write_frame_error_latched == false)
                {
                    APP_LOGE("audio_io_write_frame failed (sender silence)");
                    write_frame_error_latched = true;
                }
            }
            else
            {
                write_frame_error_latched = false;
            }
            due--;
        }
    }
    /* ============== ROLE: RECEIVER ============== */
    else
    {
        _audio_stream_rx_init_once();

        int packet_size = udp.parsePacket();

        /* Read all UDP packets in the UDP buffer. */
        while (packet_size > 0)
        {
            /* Drop packets which come from this device, e.g. by broadcast, to
             * avoid local echo/feedback. */
            if (udp.remoteIP() == WiFi.localIP())
            {
                _audio_stream_udp_drain_current_packet(packet_size);
                packet_size = udp.parsePacket();

                continue;
            }

            /* Check if the packet size corresponds to the v2 packet size. If
             * not reject it and flush UDP buffer. */
            if (packet_size != (int)AUDIO_STREAM_UDP_PACKET_BYTES)
            {
                _audio_stream_udp_drain_current_packet(packet_size);
                packet_size = udp.parsePacket();
                continue;
            }

            /* Read and parse the v2 header (same order as udp.write above)*/
            audio_stream_v2_header_t header;
            const int                header_bytes =
                udp.read((char*)&header, (int)sizeof(header));
            if (header_bytes != (int)sizeof(header))
            {
                _audio_stream_udp_drain_current_packet(packet_size -
                                                       header_bytes);
                packet_size = udp.parsePacket();
                continue;
            }

            if (header.magic[0] != AUDIO_STREAM_V2_MAGIC_0 ||
                header.magic[1] != AUDIO_STREAM_V2_MAGIC_1 ||
                header.version != (uint8_t)AUDIO_STREAM_PROTOCOL_VERSION_V2)
            {
                _audio_stream_udp_drain_current_packet(packet_size -
                                                       (int)sizeof(header));
                packet_size = udp.parsePacket();
                continue;
            }

            /* Create audio frame for each UDP packet. Each UDP packet yields
             * one audio frame. */
            audio_frame_t frame_in_fifo_rx;
            const int bytes_read = udp.read((char*)frame_in_fifo_rx.samples,
                                            sizeof(frame_in_fifo_rx.samples));

            if (bytes_read == (int)sizeof(frame_in_fifo_rx.samples))
            {
                frame_in_fifo_rx.seq = header.seq;

                if (rx_seq_valid == false)
                {
                    rx_seq       = header.seq + 1U;
                    rx_seq_valid = true;
                }
                else
                {
                    if (header.seq > rx_seq)
                    {
                        const uint32_t missing = header.seq - rx_seq;
                        APP_LOGD(
                            "RX missing %lu frame(s): expected %lu got %lu",
                            (unsigned long)missing, (unsigned long)rx_seq,
                            (unsigned long)header.seq);

                        rx_seq = header.seq + 1U;
                    }
                    else if (header.seq == rx_seq)
                    {
                        rx_seq++;
                    }
                    else
                    {
                        /* Old/out-of-order packet: don't move rx_seq backwards.
                         */
                    }
                }

                audio_frame_fifo_push(&rx_fifo, &frame_in_fifo_rx);
            }

            packet_size = udp.parsePacket();
        }

        /* From here: Read frames from RX FIFO after
         * AUDIO_STREAM_RX_PREFILL_FRAMES is reached. */
        const uint64_t now_us = get_audio_tick_now_us();
        uint16_t       due =
            get_audio_tick_due(&rx_tick, now_us, AUDIO_STREAM_TICK_MAX_DUE);

        if (due > AUDIO_STREAM_TICK_HARD_LIMIT)
        {
            /* Large stall: reset schedule and buffer to recover quickly. */
            _audio_stream_rx_reset();
            due = 0;
        }
        else if (due > AUDIO_STREAM_TICK_SOFT_LIMIT)
        {
            /* We are behind: drop old frames to keep latency bounded. */
            uint16_t to_drop = (uint16_t)(due - 1);
            while (to_drop > 0)
            {
                audio_frame_t drop;
                if (audio_frame_fifo_pop(&rx_fifo, &drop) !=
                    AUDIO_FRAME_FIFO_OK)
                {
                    break;
                }
                to_drop--;
            }
            due = 1;
        }

        /* Read all reaming audio frames in the RX FIFO. */
        while (due > 0)
        {
            if (rx_started == false)
            {
                if (get_audio_frame_fifo_count(&rx_fifo) >=
                    AUDIO_STREAM_RX_PREFILL_FRAMES)
                {
                    rx_started = true;
                }
            }

            int write_result = AUDIO_IO_OK;

            if (rx_started == true)
            {
                audio_frame_t frame_out_fifo_rx;

                if (audio_frame_fifo_pop(&rx_fifo, &frame_out_fifo_rx) ==
                    AUDIO_FRAME_FIFO_OK)
                {
                    write_result =
                        audio_io_write_frame(frame_out_fifo_rx.samples);
                }
                else
                {
                    write_result = audio_io_write_frame(silence);
                }
            }
            else
            {
                write_result = audio_io_write_frame(silence);
            }

            if (write_result != AUDIO_IO_OK)
            {
                if (write_frame_error_latched == false)
                {
                    APP_LOGE("audio_io_write_frame failed (receiver)");
                    write_frame_error_latched = true;
                }
            }
            else
            {
                write_frame_error_latched = false;
            }

            due--;
        }
    }
}
