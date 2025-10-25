/* ###### Includes ###### */
#include "call.h"
// Arduino includes
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiUdp.h>
// Driver includes
#include "peripheral_config.h"
#include "mic_drv_adc_i2s.h"
#include "spk_drv.h"
#include "rgb_led_drv.h"
#include "sd_drv.h"
// Application includes
#include "call_led_control.h"

/* ###### Private defines ###### */
#define SAMPLE_RATE 8000

// TODO: +++ Hardware specific defines should not be in application code
#define I2S_MIC_PORT I2S_NUM_0
#define I2S_SPK_PORT I2S_NUM_1

/* ###### Private functions ###### */
static void sd_to_speaker(bool incoming);

/* ###### Private variables ###### */

// UDP link for audio stream.
static WiFiUDP udp;
static const int UDP_PORT = 4210;
static IPAddress remote_ip; // Remote intercom device.

/* Hardware driver instances. */
static mic_drv_adc_i2s_t mic_drv_dev;
static spk_drv_t spk_drv_dev;
static rgb_led_drv_t rgb_led_dev;
static sd_drv_t sd_drv_in_dev;  // Audio file on SD card for incoming call
static sd_drv_t sd_drv_out_dev; // Audio file on SD card for outgoing call

/* ###### Public function implementation ###### */
void call_init()
{
    /* UDP setup. */
    udp.begin(UDP_PORT);
    Serial.println("UDP started.");

    /* Microphone setup (ADC via I2S mode). */
    const mic_drv_adc_i2s_config_t mic_drv_config = {
        .port = I2S_MIC_PORT,
        .adc_unit = MIC_ADC_UNIT, // Use ADC1 (ADC2 conflicts with Wi-Fi)
        .channel = (adc_channel_t)MIC_ADC_CHANNEL,
        .sample_rate = SAMPLE_RATE // Typically 8 kHz or 16 kHz
    };

    // TODO: + Check for relevant error codes in firmware.
    mic_drv_adc_i2s_open(&mic_drv_dev, &mic_drv_config);

    /* Speaker setup. */
    const spk_drv_config_t spk_drv_config = {
        .port = I2S_SPK_PORT,
        .channel = I2S_CHANNEL_FMT_ONLY_LEFT, // TODO. I2S channel description should be encapsulated in the driver module
        .bck_pin = SPK_SCK,
        .ws_pin = SPK_WS,
        .data_out_pin = SPK_SD,
        .sample_rate = SAMPLE_RATE};

    // TODO: + Check for relevant error codes in firmware.
    spk_drv_open(&spk_drv_dev, &spk_drv_config);

    /* RGB LED setup. */
    const rgb_led_drv_config_t rgb_led_config = {
        .red_pin = RGB_LED_RED_PIN,
        .green_pin = RGB_LED_GREEN_PIN,
        .blue_pin = RGB_LED_BLUE_PIN};

    // TODO: + Check for relevant error codes in firmware.
    rgb_led_open(&rgb_led_dev, &rgb_led_config);

    /* SD card SPI setup. */
    const sd_drv_config_t sd_cfg = {
        .cs_pin = SD_SPI_CS_PIN};

    // TODO: + Check for error codes with error handling macros
    if (sd_drv_open(&sd_drv_in_dev, &sd_cfg) != SD_DRV_OK)
    {
        Serial.println("SD init failed");
        return;
    }

    if (sd_drv_open_file(&sd_drv_in_dev, "/in.raw") != SD_DRV_OK)
    {
        Serial.println("File open failed");
        return;
    }

    if (sd_drv_open(&sd_drv_out_dev, &sd_cfg) != SD_DRV_OK)
    {
        Serial.println("SD init failed");
        return;
    }

    if (sd_drv_open_file(&sd_drv_out_dev, "/out.raw") != SD_DRV_OK)
    {
        Serial.println("File open failed");
        return;
    }
}

// void call_loop()
// {
//     if (!remote_ip)
//     {
//         rgb_led_loop(&rgb_led_dev);
//         return;
//     }

//     /* Read all packages to stay in sync, but play only the latest (newest one). */
//     int16_t latest_frame[256];
//     bool have_frame = false;
//     static int16_t silence[256] = {0};
//     int packetSize;

//     while ((packetSize = udp.parsePacket()) > 0)
//     {
//         /* Skip packets from this device (should never happen). */
//         // if (udp.remoteIP() == WiFi.localIP())
//         // {
//         //     int16_t dump[256];
//         //     udp.read((char *)dump, sizeof(dump));
//         //     continue;
//         // }

//         int16_t tmp[256];
//         udp.read((char *)tmp, sizeof(tmp));     // Read current package to stay in sync.
//         memcpy(latest_frame, tmp, sizeof(tmp)); // Save only the latest one.
//         have_frame = true;
//     }

//     if (have_frame == true)
//     {
//         spk_drv_write_256_to_512(&spk_drv_dev, latest_frame);
//     }
//     else
//     {
//         // No new audio received, play zeros (silence).
//         spk_drv_write_256_to_512(&spk_drv_dev, silence);
//     }

//     int16_t mic_udp_buffer[256];
//     mic_drv_adc_i2s_read_256(&mic_drv_dev, mic_udp_buffer);

//     udp.beginPacket(remote_ip, UDP_PORT);
//     udp.write((uint8_t *)mic_udp_buffer, sizeof(mic_udp_buffer));
//     udp.endPacket();

//     rgb_led_loop(&rgb_led_dev);
// }

// /* Measured sample rate (updated during recording). */
// static float g_measured_sample_rate_hz = 0.0f;
// /* Sample-rate measurement helpers (measures based on time between mic read blocks).
//     Uses a small circular buffer of recent intervals to compute a moving average. */
// #define MIC_SAMPLE_BLOCK_SIZE 256
// #define SAMPLE_RATE_WINDOW 8
// static unsigned long g_last_mic_read_us = 0;
// static unsigned long g_interval_buf_us[SAMPLE_RATE_WINDOW] = {0};
// static int g_interval_idx = 0;
// static bool g_interval_filled = false;
// static unsigned long g_last_rate_print_ms = 0;
// static unsigned long g_last_delta_us = 0;

void call_loop()
{
    rgb_led_loop(&rgb_led_dev);

#ifdef ROLE_SENDER

    /* --- Sender mode: capture microphone and transmit via UDP --- */
    int16_t mic_udp_buffer[256];

    mic_drv_adc_i2s_read_256(&mic_drv_dev, mic_udp_buffer);

    // // --- Measure sample rate based on time between mic read calls ---
    // unsigned long now_us = micros();
    // if (g_last_mic_read_us != 0)
    // {
    //     unsigned long delta_us = now_us - g_last_mic_read_us;
    //     g_interval_buf_us[g_interval_idx++] = delta_us;
    //     g_last_delta_us = delta_us;
    //     if (g_interval_idx >= SAMPLE_RATE_WINDOW)
    //     {
    //         g_interval_idx = 0;
    //         g_interval_filled = true;
    //     }

    //     int count = g_interval_filled ? SAMPLE_RATE_WINDOW : g_interval_idx;
    //     unsigned long sum = 0;
    //     for (int i = 0; i < count; ++i)
    //         sum += g_interval_buf_us[i];

    //     if (count > 0 && sum > 0)
    //     {
    //         float avg_delta_us = (float)sum / (float)count;
    //         g_measured_sample_rate_hz = (float)MIC_SAMPLE_BLOCK_SIZE * 1000000.0f / avg_delta_us;
    //     }
    // }
    // g_last_mic_read_us = now_us;

    // // occasional print every 1s (print last delta and moving average)
    // if (millis() - g_last_rate_print_ms >= 1000)
    // {
    //     int count = g_interval_filled ? SAMPLE_RATE_WINDOW : g_interval_idx;
    //     unsigned long sum = 0;
    //     for (int i = 0; i < count; ++i)
    //         sum += g_interval_buf_us[i];
    //     float avg_delta_us = (count > 0) ? ((float)sum / (float)count) : 0.0f;
    //     float avg_rate = (avg_delta_us > 0.0f) ? ((float)MIC_SAMPLE_BLOCK_SIZE * 1000000.0f / avg_delta_us) : 0.0f;
    //     Serial.printf("[ADC] Measured sample rate (moving): %.1f Hz, avg_delta=%0.1f us, last_delta=%u us\n",
    //                   avg_rate, avg_delta_us, (unsigned)g_last_delta_us);
    //     g_last_rate_print_ms = millis();
    // }

    // // debug: print first sample occasionally
    // // Serial.println(mic_udp_buffer[0]);

    udp.beginPacket(remote_ip, 4210);
    udp.write((uint8_t *)mic_udp_buffer, sizeof(mic_udp_buffer));
    udp.endPacket();

    // Speaker muted(silence to avoid feedback)
    static int16_t silence[256] = {0};
    spk_drv_write_256(&spk_drv_dev, silence);

#endif

#ifdef ROLE_RECEIVER
    static int16_t latest_frame[256];
    static bool have_frame = false;

    int packetSize;
    while ((packetSize = udp.parsePacket()) > 0)
    {
        // Skip packets that come from our own device
        if (udp.remoteIP() == WiFi.localIP())
        {
            uint8_t dump[512];
            udp.read((char *)dump, sizeof(dump));
            continue;
        }

        // Read the newest packet and keep only the latest one
        int16_t tmp[256];
        int bytesRead = udp.read((char *)tmp, sizeof(tmp));
        if (bytesRead == sizeof(tmp))
        {
            memcpy(latest_frame, tmp, sizeof(tmp));
            have_frame = true;
        }
    }

    // Play the latest received audio frame
    if (have_frame)
    {
        size_t bytes_written = 0;

        // --- MONO version (recommended for 8 kHz intercom) ---
        spk_drv_write_256(&spk_drv_dev, latest_frame);

        // --- OR stereo version if you configured TX as stereo ---
        // spk_drv_write_256_to_512(&spk_drv_dev, latest_frame);

        have_frame = false;
    }
#endif
}

void call_incoming_loop()
{
    rgb_led_loop(&rgb_led_dev);

    /* Read raw audio file in chunks from SD card and play audio for incoming call */
    sd_to_speaker(true);
}

void call_outgoing_loop()
{
    /* Update RGB LED. */
    rgb_led_loop(&rgb_led_dev);

    /* Read raw audio file in chunks from SD card and play audio for outgoing call */
    sd_to_speaker(false);
}

void call_set_remote_ip(IPAddress ip)
{
    remote_ip = ip;

    Serial.println("Remote IP Address set to: ");
    Serial.println(remote_ip);
}

void call_led_control_set_incoming()
{
    rgb_led_set_pulse_interval(&rgb_led_dev, RGB_LED_PULSE_INTERVAL_FAST);
    rgb_led_set_color(&rgb_led_dev, RGB_LED_COLOR_PURPLE);
}

void call_led_control_set_outgoing()
{
    rgb_led_set_pulse_interval(&rgb_led_dev, RGB_LED_PULSE_INTERVAL_SLOW);
    rgb_led_set_color(&rgb_led_dev, RGB_LED_COLOR_GREEN);
}

void call_led_control_set_off()
{
    rgb_led_force_off(&rgb_led_dev);
}

void call_led_control_set_during_call()
{
    rgb_led_set_pulse_interval(&rgb_led_dev, RGB_LED_PULSE_INTERVAL_ALWAYS_ON);
    rgb_led_set_color(&rgb_led_dev, RGB_LED_COLOR_GREEN);
}

void call_clear_audio_buffers()
{
    mic_drv_adc_i2s_clear_dma_buffer(&mic_drv_dev);
    spk_drv_clear_dma_buffer(&spk_drv_dev);
}

void call_reset_audio_files()
{
    sd_drv_seek(&sd_drv_in_dev, 0);
    sd_drv_seek(&sd_drv_out_dev, 0);
}

/* ###### Private functions implementation ###### */
static void sd_to_speaker(bool incoming)
{
    /* Read audio file in chunks and play */
    uint8_t read_sd_buffer[512];
    int16_t pcm_buffer[256];
    int bytes_read = 0;

    if (incoming == true)
    {
        bytes_read = sd_drv_read(&sd_drv_in_dev, read_sd_buffer, sizeof(read_sd_buffer));
        if (bytes_read <= 0)
        {
            sd_drv_seek(&sd_drv_in_dev, 0); // Restart from beginning, set file pointer to beginning of file.
            bytes_read = sd_drv_read(&sd_drv_in_dev, read_sd_buffer, sizeof(read_sd_buffer));
        }
    }
    else
    {
        bytes_read = sd_drv_read(&sd_drv_out_dev, read_sd_buffer, sizeof(read_sd_buffer));
        if (bytes_read <= 0)
        {
            sd_drv_seek(&sd_drv_out_dev, 0); // Restart from beginning, set file pointer to beginning of file.
            bytes_read = sd_drv_read(&sd_drv_out_dev, read_sd_buffer, sizeof(read_sd_buffer));
        }
    }

    if (bytes_read > 0)
    {
        // Pad with 0 to avoid high pitch tunes when audio track replays and bytes read is less than a full buffer.
        memset(pcm_buffer, 0, sizeof(pcm_buffer));
        memcpy(pcm_buffer, read_sd_buffer, bytes_read);

        spk_drv_write_256_to_512(&spk_drv_dev, pcm_buffer);
    }
}
