/** @file audio_stream.cpp
 *
 * @brief UDP audio streaming helper.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */
#include "audio_stream.h"
#include <Arduino.h>
#include <WiFiUdp.h>
#include <string.h>
// Logging includes
#define APP_LOG_TAG "audio.stream"
#include "logging/app_log.h"
// Application includes
#include "platform/audio_pipeline/audio_frame.h"
#include "platform/audio_pipeline/audio_frame_fifo.h"
#include "platform/audio_pipeline/audio_tick.h"
#include "platform/audio_io/audio_io.h"

static WiFiUDP udp;
static const int UDP_PORT = 4210; // TODO: Put UDP port to config file.
static IPAddress remote_ip;
static volatile bool role_sender = false;

/* Tick catch-up policy */
#define AUDIO_STREAM_TICK_MAX_DUE 8
#define AUDIO_STREAM_TICK_SOFT_LIMIT 2
#define AUDIO_STREAM_TICK_HARD_LIMIT 6

/* ###### RX playback buffering/timing ###### */
#define AUDIO_STREAM_RX_FIFO_CAPACITY_FRAMES 12
#define AUDIO_STREAM_RX_PREFILL_FRAMES 3

static audio_frame_t rx_fifo_storage[AUDIO_STREAM_RX_FIFO_CAPACITY_FRAMES];
static audio_frame_fifo_t rx_fifo;
static audio_tick_t rx_tick;
static bool rx_initialized = false;
static bool rx_started = false;
static uint32_t rx_seq = 0;

/* ###### TX FIFO ADC buffering/timing (48kHz -> 8 kHz) ###### */
#define AUDIO_STREAM_TX_FIFO_CAPACITY_FRAMES 8

static audio_frame_t tx_fifo_storage[AUDIO_STREAM_TX_FIFO_CAPACITY_FRAMES];
static audio_frame_fifo_t tx_fifo;
static audio_tick_t tx_tick;
static bool tx_initialized = false;
static uint32_t tx_seq = 0;

static void audio_stream_rx_init_once_()
{
    if (true == rx_initialized)
    {
        return;
    }

    (void)audio_frame_fifo_init(&rx_fifo,
                                rx_fifo_storage,
                                AUDIO_STREAM_RX_FIFO_CAPACITY_FRAMES,
                                AUDIO_FRAME_FIFO_OVERFLOW_OVERWRITE_OLDEST);

    (void)audio_tick_init(&rx_tick, (uint32_t)AUDIO_FRAME_PERIOD_MS * 1000U);
    (void)audio_tick_reset(&rx_tick, get_audio_tick_now_us());

    rx_started = false;
    rx_seq = 0;
    rx_initialized = true;
}

static void audio_stream_rx_reset_()
{
    audio_stream_rx_init_once_();

    (void)audio_frame_fifo_clear(&rx_fifo);
    rx_started = false;
    rx_seq = 0;
    (void)audio_tick_reset(&rx_tick, get_audio_tick_now_us());
}

static void audio_stream_tx_init_once_()
{
    if (true == tx_initialized)
    {
        return;
    }

    (void)audio_frame_fifo_init(&tx_fifo,
                                tx_fifo_storage,
                                AUDIO_STREAM_TX_FIFO_CAPACITY_FRAMES,
                                AUDIO_FRAME_FIFO_OVERFLOW_OVERWRITE_OLDEST);

    (void)audio_tick_init(&tx_tick, (uint32_t)AUDIO_FRAME_PERIOD_MS * 1000U);
    (void)audio_tick_reset(&tx_tick, get_audio_tick_now_us());

    tx_seq = 0;
    tx_initialized = true;
}

static void audio_stream_tx_reset_()
{
    audio_stream_tx_init_once_();

    (void)audio_frame_fifo_clear(&tx_fifo);
    tx_seq = 0;
    (void)audio_tick_reset(&tx_tick, get_audio_tick_now_us());
}

int audio_stream_init()
{
    udp.begin(UDP_PORT);
    audio_stream_rx_init_once_();
    audio_stream_tx_init_once_();
    return AUDIO_STREAM_OK;
}

void audio_stream_set_remote_ip(IPAddress ip)
{
    remote_ip = ip;

    const String remote_ip_str = remote_ip.toString();
    APP_LOGI("Remote IP Address set to: %s", remote_ip_str.c_str());
}

void audio_stream_flush_rx()
{
    while (udp.parsePacket() > 0)
    {
        uint8_t dump[512];
        udp.read((char *)dump, sizeof(dump));
    }

    audio_stream_rx_reset_();
    audio_stream_tx_reset_();
}

void audio_stream_set_role_sender()
{
    audio_io_clear_buffers();
    audio_stream_flush_rx();
    role_sender = true;
}

void audio_stream_set_role_receiver()
{
    audio_io_clear_buffers();
    audio_stream_flush_rx();
    role_sender = false;
}

void audio_stream_loop()
{
    static int16_t silence[AUDIO_FRAME_SAMPLES] = {0};
    static int16_t mic_udp_buffer[AUDIO_FRAME_SAMPLES];

    if (true == role_sender)
    {
        // if (AUDIO_IO_OK != audio_io_read_frame(mic_udp_buffer))
        // {
        //     (void)audio_io_write_frame(silence);
        //     return;
        // }
        // udp.beginPacket(remote_ip, UDP_PORT);
        // udp.write((uint8_t *)mic_udp_buffer, sizeof(mic_udp_buffer));
        // udp.endPacket();
        // (void)audio_io_write_frame(silence);
        audio_stream_tx_init_once_();

        if (AUDIO_IO_OK == audio_io_read_frame(mic_udp_buffer))
        {
            audio_frame_t in;
            memcpy(in.samples, mic_udp_buffer, sizeof(in.samples));
            in.seq = tx_seq++;
            (void)audio_frame_fifo_push(&tx_fifo, &in);
        }

        const uint64_t now_us = get_audio_tick_now_us();
        uint16_t due = get_audio_tick_due(&tx_tick, now_us, AUDIO_STREAM_TICK_MAX_DUE);

        if (due > AUDIO_STREAM_TICK_HARD_LIMIT)
        {
            /* Large stall: reset schedule and buffer to recover quickly. */
            audio_stream_tx_reset_();
            due = 0;
        }
        else if (due > AUDIO_STREAM_TICK_SOFT_LIMIT)
        {
            /* We are behind: drop old frames to keep latency bounded. */
            uint16_t to_drop = (uint16_t)(due - 1);
            while (to_drop > 0)
            {
                audio_frame_t drop;
                if (AUDIO_FRAME_FIFO_OK != audio_frame_fifo_pop(&tx_fifo, &drop))
                {
                    break;
                }
                to_drop--;
            }
            due = 1;
        }

        while (due > 0)
        {
            if (remote_ip != IPAddress())
            {
                audio_frame_t out;
                if (AUDIO_FRAME_FIFO_OK != audio_frame_fifo_pop(&tx_fifo, &out))
                {
                    memcpy(out.samples, silence, sizeof(out.samples));
                    out.seq = tx_seq;
                }

                udp.beginPacket(remote_ip, UDP_PORT);
                udp.write((uint8_t *)out.samples, sizeof(out.samples));
                udp.endPacket();
            }

            (void)audio_io_write_frame(silence);
            due--;
        }
    }
    else // role: receiver
    {
        audio_stream_rx_init_once_();

        int packetSize;
        while ((packetSize = udp.parsePacket()) > 0)
        {
            if (udp.remoteIP() == WiFi.localIP())
            {
                uint8_t dump[512];
                udp.read((char *)dump, sizeof(dump));
                continue;
            }

            audio_frame_t frame;
            const int bytesRead = udp.read((char *)frame.samples, sizeof(frame.samples));
            if ((int)sizeof(frame.samples) == bytesRead)
            {
                frame.seq = rx_seq++;
                (void)audio_frame_fifo_push(&rx_fifo, &frame);
            }
        }

        const uint64_t now_us = get_audio_tick_now_us();
        uint16_t due = get_audio_tick_due(&rx_tick, now_us, AUDIO_STREAM_TICK_MAX_DUE);

        if (due > AUDIO_STREAM_TICK_HARD_LIMIT)
        {
            /* Large stall: reset schedule and buffer to recover quickly. */
            audio_stream_rx_reset_();
            due = 0;
        }
        else if (due > AUDIO_STREAM_TICK_SOFT_LIMIT)
        {
            /* We are behind: drop old frames to keep latency bounded. */
            uint16_t to_drop = (uint16_t)(due - 1);
            while (to_drop > 0)
            {
                audio_frame_t drop;
                if (AUDIO_FRAME_FIFO_OK != audio_frame_fifo_pop(&rx_fifo, &drop))
                {
                    break;
                }
                to_drop--;
            }
            due = 1;
        }

        while (due > 0)
        {
            if (false == rx_started)
            {
                if (get_audio_frame_fifo_count(&rx_fifo) >= AUDIO_STREAM_RX_PREFILL_FRAMES)
                {
                    rx_started = true;
                }
            }

            if (true == rx_started)
            {
                audio_frame_t out;
                if (AUDIO_FRAME_FIFO_OK == audio_frame_fifo_pop(&rx_fifo, &out))
                {
                    (void)audio_io_write_frame(out.samples);
                }
                else
                {
                    (void)audio_io_write_frame(silence);
                }
            }
            else
            {
                (void)audio_io_write_frame(silence);
            }

            due--;
        }
    }
}
