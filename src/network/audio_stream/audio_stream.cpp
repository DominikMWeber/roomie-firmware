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
// Logging includes
#define APP_LOG_TAG "audio.stream"
#include "logging/app_log.h"
// Application includes
#include "platform/audio_io/audio_io.h"

static WiFiUDP udp;
static const int UDP_PORT = 4210;
static IPAddress remote_ip;
static volatile bool role_sender = false;

int audio_stream_init_network()
{
    udp.begin(UDP_PORT);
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
    static int16_t silence[AUDIO_IO_FRAME_SAMPLES] = {0};
    int16_t mic_udp_buffer[AUDIO_IO_FRAME_SAMPLES];

    if (true == role_sender)
    {
        if (AUDIO_IO_OK != audio_io_read_frame(mic_udp_buffer))
        {
            (void)audio_io_write_frame(silence);
            return;
        }
        udp.beginPacket(remote_ip, UDP_PORT);
        udp.write((uint8_t *)mic_udp_buffer, sizeof(mic_udp_buffer));
        udp.endPacket();
        (void)audio_io_write_frame(silence);
    }
    else
    {
        static int16_t latest_frame[AUDIO_IO_FRAME_SAMPLES];
        static bool have_frame = false;

        int packetSize;
        while ((packetSize = udp.parsePacket()) > 0)
        {
            if (udp.remoteIP() == WiFi.localIP())
            {
                uint8_t dump[512];
                udp.read((char *)dump, sizeof(dump));
                continue;
            }
            int16_t tmp[AUDIO_IO_FRAME_SAMPLES];
            int bytesRead = udp.read((char *)tmp, sizeof(tmp));
            if (sizeof(tmp) == bytesRead)
            {
                memcpy(latest_frame, tmp, sizeof(tmp));
                have_frame = true;
            }
        }
        if (true == have_frame)
        {
            (void)audio_io_write_frame(latest_frame);
            have_frame = false;
        }
    }
}
