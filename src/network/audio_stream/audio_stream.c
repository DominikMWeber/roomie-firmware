/** @file audio_stream.c
 *
 * @brief Full-duplex UDP PCM audio stream.
 *
 * @details
 * Implements a small real-time audio pipeline on top of UDP. Both directions
 * run unconditionally, every pass of audio_stream_loop():
 * - TX: reads PCM frames from the microphone (`audio_io_read_frame()`),
 * buffers them in a FIFO, and transmits one UDP datagram per audio frame.
 * - RX: parses incoming datagrams, buffers frames in an RX FIFO, and plays
 * them out on a tick.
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
#include <errno.h>
#include <esp_timer.h>
#include <lwip/sockets.h>
#include <string.h>
// Logging includes
#define APP_LOG_TAG "network.audio.stream"
#include "logging/app_log.h"
// Application includes
#include "aec/aec.h"
#include "logging/app_base_log.h"
#include "logging/timing_debug.h"
#include "network/wifi_manager/wifi_manager.h"
#include "peripheral_config.h"
#include "platform/audio_io/audio_io.h"
#include "platform/audio_pipeline/audio_frame.h"
#include "platform/audio_pipeline/audio_frame_fifo.h"
#include "platform/audio_pipeline/audio_tick.h"

/* UDP socket. Non-blocking RX polling is done per-call via MSG_DONTWAIT
 * (matching coap_comm.c's pattern), not via a non-blocking socket -- sendto()
 * on a UDP socket doesn't block in practice either way. */
static int        udp_sock = -1;
static const int  UDP_PORT = AUDIO_STREAM_UDP_PORT;
/* Active call peer address used for outgoing UDP packets. remote_ip_set
 * replaces the old Arduino `IPAddress() ` default-constructed sentinel. */
static struct sockaddr_in active_call_remote_addr = {0};
static bool               remote_ip_set            = false;

/* Max expected datagram size plus a margin, so a legitimately-sized v2
 * packet is never mistaken for a truncated oversized one (recvfrom() with a
 * too-small buffer silently discards the excess for UDP, rather than leaving
 * it pending). */
#define AUDIO_STREAM_RECV_BUF_BYTES (AUDIO_STREAM_UDP_PACKET_BYTES + 32)

/* Cooldown after a failed UDP send (e.g. WiFi TX queue full during a radio
 * hiccup/dropout): skip attempting further sends for this long instead of
 * retrying every single pass. The frame is still drained from tx_fifo either
 * way (it's lost either way while the link is down) -- this only stops
 * wasting time on repeated doomed sendto() calls, which otherwise directly
 * eats into the per-frame CPU budget right when the system can least afford
 * it. ~9 frame periods: long enough to stop hammering a genuinely down link,
 * short enough to resume quickly once it recovers. */
#define AUDIO_STREAM_SEND_FAIL_COOLDOWN_US (150 * 1000)
static int64_t last_send_failure_us = -AUDIO_STREAM_SEND_FAIL_COOLDOWN_US;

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

/* ###### AEC (acoustic echo cancellation) ###### */
#define AEC_FILTER_LENGTH_SAMPLES                                              \
    2048 // 128 ms @ 16 kHz; starting point, needs hardware tuning.
#define AEC_REF_DELAY_FRAMES                                                   \
    2 // ~32 ms: the hardware floor (16 ms mic DMA capture time + 16 ms minimum
      // speaker DMA write-ahead) - real delay can only be longer than this.
      // Deliberately kept at the low end: the adaptive filter
      // (AEC_FILTER_LENGTH_SAMPLES) can only extend its reach to LONGER delays
      // than this reference, never shorter, so underestimating here is safe
      // while overestimating silently loses coverage.

static aec_t    aec_dev;
static bool     aec_ready = false;
static int16_t  aec_ref_ring[AEC_REF_DELAY_FRAMES][AUDIO_FRAME_SAMPLES];
static uint16_t aec_ref_ring_write_idx = 0;
static int16_t  aec_out_buffer[AUDIO_FRAME_SAMPLES];

/* Bring-up instrumentation: aec_process() CPU cost, see timing_debug.h. */
#define AEC_TIMING_LOG_INTERVAL_CALLS 100 // ~1.6s @ 16ms/frame
static timing_stat_t aec_timing = TIMING_STAT_INIT;

/* Time spent blocked in audio_io_read_frame()/write_frame() this pass
 * (mic/speaker DMA wait, not CPU work); read by main.cpp via
 * audio_stream_get_last_pass_dma_us(). */
static int64_t audio_stream_last_pass_dma_us = 0;

/* NOTE on tx_seq:
tx_seq counts every audio frame created on the sender side (mic frames pushed
into the TX FIFO + generated silence frames on FIFO underrun). It does not count
frames that were dropped/overwritten in the FIFO or any extra “send attempts”
beyond those created frames. By doing this, the receiver can detect
dropped/missing frames in the end-to-end pipeline (e.g., TX FIFO drops, network
loss, RX FIFO drops) by observing gaps in seq. */

/* ###### Private functions ###### */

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
 * @brief Initialize RX FIFO buffer + audio tick. Drains any pending UDP
 * packets and clears RX FIFO buffer.
 */
static void _audio_stream_rx_reset()
{
    _audio_stream_rx_init_once();

    /* Drain any pending datagrams -- each recvfrom() consumes exactly one
     * whole packet, no separate "current packet" draining is needed the way
     * Arduino's WiFiUDP required. */
    uint8_t discard[AUDIO_STREAM_RECV_BUF_BYTES];
    while (recvfrom(udp_sock, discard, sizeof(discard), MSG_DONTWAIT, NULL,
                    NULL) >= 0)
    {
        /* keep draining */
    }

    audio_frame_fifo_clear(&rx_fifo);
    rx_started   = false;
    rx_seq       = 0;
    rx_seq_valid = false;

    audio_tick_reset(&rx_tick, get_audio_tick_now_us());

    /* Avoid feeding a stale far-end reference into aec_process() after a flush.
     */
    memset(aec_ref_ring, 0, sizeof(aec_ref_ring));
    aec_ref_ring_write_idx = 0;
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
 * @brief Flush UDP buffer + reset RX FIFO buffer.
 */
static void _audio_stream_flush_rx() { _audio_stream_rx_reset(); }

/**
 * @brief Reset TX FIFO buffer.
 */
static void _audio_stream_flush_tx() { _audio_stream_tx_reset(); }

/* ###### Public functions ###### */

int audio_stream_init()
{
    udp_sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (udp_sock < 0)
    {
        APP_LOGE("Failed to create UDP socket");
        return AUDIO_STREAM_ERROR;
    }

    struct sockaddr_in bind_addr = {0};
    bind_addr.sin_family         = AF_INET;
    bind_addr.sin_port           = htons(UDP_PORT);
    bind_addr.sin_addr.s_addr    = INADDR_ANY;

    if (bind(udp_sock, (struct sockaddr*)&bind_addr, sizeof(bind_addr)) < 0)
    {
        APP_LOGE("Failed to bind UDP socket on port %d", UDP_PORT);
        close(udp_sock);
        udp_sock = -1;
        return AUDIO_STREAM_ERROR;
    }

    _audio_stream_rx_init_once();
    _audio_stream_tx_init_once();

    const aec_config_t aec_cfg = {
        .frame_size     = AUDIO_FRAME_SAMPLES,
        .sample_rate_hz = AUDIO_FRAME_SAMPLE_RATE_HZ,
        .filter_length  = AEC_FILTER_LENGTH_SAMPLES,
        /* Disabled: speex_preprocess_run() was estimated to cost roughly 40% of
         * aec_process()'s total CPU time, and measurement showed a release
         * build still spends ~12.7ms/16ms frame budget in aec_process() alone
         * -- too tight to keep. MDF-only cancellation loses cleanup of
         * residual/ nonlinear echo the linear filter can't model, but stays
         * correct; re-enable only after the CPU budget has real headroom to
         * spare. */
        .enable_residual_suppression = false,
        .log =
            {
                .fn    = app_base_log,
                .tag   = "dsp.aec",
                .level = BASE_LOG_INFO,
            },
    };

    aec_ready = (aec_open(&aec_dev, &aec_cfg) == AEC_OK);

    if (aec_ready == false)
    {
        /* Non-fatal: AEC is an enhancement, not a call-blocking dependency.
         * The TX path falls back to raw-mic passthrough below. */
        APP_LOGE("Failed to open AEC - continuing without echo cancellation");
    }

    return AUDIO_STREAM_OK;
}

void audio_stream_set_remote_ip(uint32_t ip)
{
    memset(&active_call_remote_addr, 0, sizeof(active_call_remote_addr));
    active_call_remote_addr.sin_family      = AF_INET;
    active_call_remote_addr.sin_port        = htons(UDP_PORT);
    active_call_remote_addr.sin_addr.s_addr = ip;
    remote_ip_set                           = true;

    const uint8_t* b = (const uint8_t*)&ip;
    APP_LOGI("Remote IP Address set to: %d.%d.%d.%d", b[0], b[1], b[2], b[3]);
}

void audio_stream_flush_all()
{
    _audio_stream_flush_rx(); // Drains UDP buffer, flushes RX FIFO and resets
                              // RX state
    _audio_stream_flush_tx(); // Flushes TX FIFO and resets TX state
}

void audio_stream_loop()
{
    static int16_t silence[AUDIO_FRAME_SAMPLES] = {0};
    static int16_t mic_udp_buffer[AUDIO_FRAME_SAMPLES];

    audio_stream_last_pass_dma_us = 0;

    /* ============== TX: mic capture -> tx_fifo -> UDP send (runs every pass,
     * full-duplex) ============== */
    {
        _audio_stream_tx_init_once();

        const int64_t read_frame_start_us = timing_now_us();
        const int     read_frame_result   = audio_io_read_frame(mic_udp_buffer);
        audio_stream_last_pass_dma_us += timing_now_us() - read_frame_start_us;

        if (read_frame_result == AUDIO_IO_OK)
        {
            audio_frame_t  frame_in_fifo_tx;
            const int16_t* tx_samples =
                mic_udp_buffer; // default: raw mic passthrough

            if (aec_ready == true)
            {
                /* Oldest/about-to-be-overwritten ring slot = time-aligned
                 * far-end reference. */
                const int16_t* far_end_ref =
                    aec_ref_ring[aec_ref_ring_write_idx];

                const int64_t aec_call_start_us = timing_now_us();
                const int     aec_call_result   = aec_process(
                    &aec_dev, mic_udp_buffer, far_end_ref, aec_out_buffer);

                timing_stat_sample(&aec_timing,
                                    timing_now_us() - aec_call_start_us);
                if (timing_stat_due(&aec_timing, AEC_TIMING_LOG_INTERVAL_CALLS))
                {
                    TIMING_LOG_AND_RESET(&aec_timing, "aec_process()");
                }

                if (aec_call_result == AEC_OK)
                {
                    tx_samples = aec_out_buffer;
                }
                // else: aec_process failed for this frame -> tx_samples stays
                // as raw mic passthrough.
            }

            /* Directly copy samples from mic buffer to audio frame since they
             * have the same sample rate. */
            memcpy(frame_in_fifo_tx.samples, tx_samples,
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
            if (remote_ip_set == true) // if active call peer IP is set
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

                const int64_t now_us = esp_timer_get_time();

                if (now_us - last_send_failure_us >=
                    AUDIO_STREAM_SEND_FAIL_COOLDOWN_US)
                {
                    /* One contiguous buffer -- unlike Arduino's WiFiUDP,
                     * raw sockets don't coalesce multiple write() calls into
                     * one datagram, so header+payload must be assembled
                     * before a single sendto(). */
                    uint8_t packet_buf[AUDIO_STREAM_UDP_PACKET_BYTES];
                    memcpy(packet_buf, &header, sizeof(header));
                    memcpy(packet_buf + sizeof(header),
                           frame_out_fifo_tx.samples,
                           sizeof(frame_out_fifo_tx.samples));

                    int sent = sendto(udp_sock, packet_buf, sizeof(packet_buf),
                                      0,
                                      (struct sockaddr*)&active_call_remote_addr,
                                      sizeof(active_call_remote_addr));

                    if (sent < 0)
                    {
                        last_send_failure_us = now_us;
                    }
                }
                /* else:
                 * Still within the post-failure cooldown.
                 * Frame is dropped (already popped/consumed above) without
                 * attempting to send, to avoid hammering a down link every
                 * pass. */
            }

            due--;
        }
    }
    /* ============== RX: UDP receive -> rx_fifo -> speaker write (runs every
     * pass, full-duplex) ============== */
    {
        _audio_stream_rx_init_once();

        /* Read all pending UDP packets. Each recvfrom() consumes exactly one
         * whole datagram (unlike Arduino's parsePacket()/read() two-step). */
        for (;;)
        {
            uint8_t            packet_buf[AUDIO_STREAM_RECV_BUF_BYTES];
            struct sockaddr_in from_addr;
            socklen_t          from_len = sizeof(from_addr);

            int recv_len =
                recvfrom(udp_sock, packet_buf, sizeof(packet_buf),
                        MSG_DONTWAIT, (struct sockaddr*)&from_addr, &from_len);

            if (recv_len < 0)
            {
                /* EAGAIN/EWOULDBLOCK = no more packets pending this pass. */
                if (errno != EAGAIN && errno != EWOULDBLOCK)
                {
                    APP_LOGW("audio_stream recvfrom error (errno=%d)", errno);
                }
                break;
            }

            /* Drop packets which come from this device, e.g. by broadcast, to
             * avoid local echo/feedback. */
            if (from_addr.sin_addr.s_addr == wifi_get_local_ip())
            {
                continue;
            }

            /* Check if the packet size corresponds to the v2 packet size. If
             * not, reject it. */
            if (recv_len != (int)AUDIO_STREAM_UDP_PACKET_BYTES)
            {
                continue;
            }

            /* Parse the v2 header (same layout as the sendto() buffer above). */
            audio_stream_v2_header_t header;
            memcpy(&header, packet_buf, sizeof(header));

            if (header.magic[0] != AUDIO_STREAM_V2_MAGIC_0 ||
                header.magic[1] != AUDIO_STREAM_V2_MAGIC_1 ||
                header.version != (uint8_t)AUDIO_STREAM_PROTOCOL_VERSION_V2)
            {
                continue;
            }

            /* Create audio frame for each UDP packet. Each UDP packet yields
             * one audio frame. */
            audio_frame_t frame_in_fifo_rx;
            memcpy(frame_in_fifo_rx.samples, packet_buf + sizeof(header),
                  sizeof(frame_in_fifo_rx.samples));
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
                    APP_LOGD("RX missing %lu frame(s): expected %lu got %lu",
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

            int            write_result = AUDIO_IO_OK;
            audio_frame_t  frame_out_fifo_rx;
            const int16_t* spk_frame_out = silence; // default: nothing to play

            if (rx_started == true)
            {
                if (audio_frame_fifo_pop(&rx_fifo, &frame_out_fifo_rx) ==
                    AUDIO_FRAME_FIFO_OK)
                {
                    spk_frame_out = frame_out_fifo_rx.samples;
                }
            }

            const int64_t write_frame_start_us = timing_now_us();
            write_result = audio_io_write_frame(spk_frame_out);
            audio_stream_last_pass_dma_us +=
                timing_now_us() - write_frame_start_us;

            /* AEC reference capture: record exactly what was just sent to the
             * speaker (including synthesized silence), so the TX path can pull
             * a time-aligned far-end reference for aec_process(). */
            memcpy(aec_ref_ring[aec_ref_ring_write_idx], spk_frame_out,
                   sizeof(aec_ref_ring[aec_ref_ring_write_idx]));

            aec_ref_ring_write_idx =
                (uint16_t)((aec_ref_ring_write_idx + 1) % AEC_REF_DELAY_FRAMES);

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

int64_t audio_stream_get_last_pass_dma_us()
{
    return audio_stream_last_pass_dma_us;
}
