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
// DSP includes
#include "emb_dsp/vox.h"
// Application includes
#include "call_led_control.h"
#include "mqtt/mqtt.h"

// TODO: +++ Improve audio quality
// TODO: + Use VOX state to control audio transmission (currently always transmitting)

/* ###### Private defines ###### */
#define SAMPLE_RATE 8000 // 8 kHz sample rate for intercom audio

/* ###### Private functions ###### */
static void sd_to_speaker(bool incoming);

/* ###### Private variables ###### */

// UDP link for audio stream.
static WiFiUDP udp;
static const int UDP_PORT = 4210;
static IPAddress remote_ip; // Remote intercom device.

/* Hardware driver instances. */
static mic_drv_adc_i2s_t mic_drv_dev; // Microphone driver instance
static spk_drv_t spk_drv_dev;         // Speaker driver instance
static rgb_led_drv_t rgb_led_dev;     // RGB LED for call status indication
static sd_drv_t sd_drv_in_dev;        // Audio file on SD card for incoming call
static sd_drv_t sd_drv_out_dev;       // Audio file on SD card for outgoing call

/* DSP algorithm instances. */
static vox_t vox_instance;       // Voice activity detection instance
static bool role_sender = false; // Sending audio is only allowed when in sender role (half-duplex mode, managed via MQTT by roomie server).

/* ###### Public function implementation ###### */
void call_init()
{
    /* Network Setup */
    udp.begin(UDP_PORT);

    /* Audio Hardware Setup */
    const mic_drv_adc_i2s_config_t mic_drv_config = {
        .port = I2S_MIC_PORT,
        .adc_unit = MIC_ADC_UNIT,
        .channel = (adc_channel_t)MIC_ADC_CHANNEL,
        .sample_rate = SAMPLE_RATE,
        .dc_bias_voltage = 1.25f, // MAX9814 microphone DC bias voltage
    };

    if (mic_drv_adc_i2s_open(&mic_drv_dev, &mic_drv_config) != MIC_DRV_ADC_I2S_OK)
    {
        // TODO: + Implement proper error handling and recovery
        return;
    }

    const spk_drv_config_t spk_drv_config = {
        .port = I2S_SPK_PORT,
        .bck_pin = SPK_SCK,
        .ws_pin = SPK_WS,
        .data_out_pin = SPK_SD,
        .sample_rate = SAMPLE_RATE};

    if (spk_drv_open(&spk_drv_dev, &spk_drv_config) != SPK_DRV_OK)
    {
        // TODO: + Implement proper error handling and recovery
        return;
    }

    /* Peripheral Hardware Setup */
    const rgb_led_drv_config_t rgb_led_config = {
        .red_pin = RGB_LED_RED_PIN,
        .green_pin = RGB_LED_GREEN_PIN,
        .blue_pin = RGB_LED_BLUE_PIN};

    if (rgb_led_open(&rgb_led_dev, &rgb_led_config) != RGB_LED_DRV_OK)
    {
        // TODO: + Implement proper error handling and recovery
        return;
    }

    /* Storage Setup */
    const sd_drv_config_t sd_cfg = {
        .cs_pin = SD_SPI_CS_PIN};

    if (sd_drv_open(&sd_drv_in_dev, &sd_cfg) != SD_DRV_OK)
    {
        // TODO: + Implement proper error handling and recovery
        return;
    }

    if (sd_drv_open_file(&sd_drv_in_dev, "/in.raw") != SD_DRV_OK)
    {
        // TODO: + Implement proper error handling and recovery
        return;
    }

    if (sd_drv_open(&sd_drv_out_dev, &sd_cfg) != SD_DRV_OK)
    {
        // TODO: + Implement proper error handling and recovery
        return;
    }

    if (sd_drv_open_file(&sd_drv_out_dev, "/out.raw") != SD_DRV_OK)
    {
        // TODO: + Implement proper error handling and recovery
        return;
    }

    /* Voice Activity (VOX) Algorithm Setup */
    const vox_config_t vox_config = {
        .threshold = 0.02f,
        .attack_time_ms = 5.0f,
        .release_time_ms = 50.0f,
        .sample_rate = SAMPLE_RATE};

    if (vox_open(&vox_instance, &vox_config) != VOX_OK)
    {
        // TODO: + Implement proper error handling and recovery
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

/**
 * @brief Main call processing loop with VOX-based voice activity detection
 *
 * Features:
 * - Voice activity detection with proper millisecond timing
 * - MQTT publishing on voice activity state changes
 * - Real-time audio transmission when voice detected
 * - Integration with Home Automation system
 */
void call_loop()
{
    rgb_led_loop(&rgb_led_dev);

#ifdef ROLE_SENDER

    /* --- Sender mode: capture microphone and transmit via UDP --- */
    int16_t mic_udp_buffer[256];
    mic_drv_adc_i2s_read_256(&mic_drv_dev, mic_udp_buffer);

    // Time-critical: Send audio data immediately to minimize latency
    udp.beginPacket(remote_ip, 4210);
    udp.write((uint8_t *)mic_udp_buffer, sizeof(mic_udp_buffer));
    udp.endPacket();

    /* VOX processing - detect voice activity */
    bool voice_active = vox_process_int16(&vox_instance, mic_udp_buffer, 256);

    static bool last_voice_state = false;
    if (voice_active != last_voice_state)
    {
        if (voice_active)
        {
            Serial.println("VOX: Voice activity detected - publishing MQTT");
            mqtt_publish_voice_activity_start();
            mqtt_dispatch();
        }
        else
        {
            Serial.println("VOX: Voice activity stopped - publishing MQTT");
            mqtt_publish_voice_activity_stop();
            mqtt_dispatch();
        }
        last_voice_state = voice_active;
    }

    // Enhanced debug output to understand VOX behavior
    // static unsigned long last_vox_print = 0;
    // if (millis() - last_vox_print > 500) // Print every 500ms for better tuning
    // {
    //     // Calculate current RMS energy for debugging
    //     float sum_squares = 0.0f;
    //     for (int i = 0; i < 256; i++)
    //     {
    //         float sample = (float)mic_udp_buffer[i] / 32768.0f; // Normalize to -1.0 to +1.0
    //         sum_squares += sample * sample;
    //     }
    //     float rms_energy = sqrtf(sum_squares / 256.0f);

    //     // Show VOX internal state for debugging
    //     Serial.printf("VOX: %s | RMS: %.4f | Thresh: %.3f | Smoothed: %.4f | AttackCnt: %d/%d | ReleaseCnt: %d/%d\n",
    //                   voice_active ? "VOICE" : "quiet",
    //                   rms_energy, vox_instance.threshold, vox_instance.smoothed_energy,
    //                   vox_instance.attack_counter, vox_instance.attack_samples,
    //                   vox_instance.release_counter, vox_instance.release_samples);
    //     last_vox_print = millis();
    // }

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

void call_set_role_sender()
{
    role_sender = true;
    Serial.println("CALL: Role set to SENDER");
}

void call_set_role_receiver()
{
    role_sender = false;
    Serial.println("CALL: Role set to RECEIVER");
}

/* ###### Private functions implementation ###### */
/**
 * @brief Streams audio data from SD card to speaker in real-time chunks
 *
 * This function reads raw audio data from SD card files and outputs it to the speaker
 * driver. It handles automatic file looping for continuous playback during call states.
 * The function manages two separate audio files for incoming and outgoing call scenarios.
 *
 * @param incoming Boolean flag to select audio source:
 *                 - true: Play incoming call audio (from "/in.raw" file)
 *                 - false: Play outgoing call audio (from "/out.raw" file)
 *
 * @details
 * - Reads 512 bytes from SD card per call (256 samples × 2 bytes/sample)
 * - Automatically loops audio file when reaching end-of-file
 * - Zero-padds partial buffers to prevent audio artifacts
 * - Outputs 256 samples to speaker driver for consistent audio flow
 *
 * @note This function is designed for blocking I/O and should be called from
 *       the appropriate call state loops (incoming/outgoing) at audio sample rate
 */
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

        spk_drv_write_256(&spk_drv_dev, pcm_buffer);
    }
}
