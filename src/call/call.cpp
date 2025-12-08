/* ###### Includes ###### */
#include "call.h"
// Arduino includes
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiUdp.h>
// Driver includes
#include "peripheral_config.h"
#include "inmp441_drv.h"
#include "max98357a_drv.h"
#include "rgb_led_drv.h"
#include "sd_drv.h"
// DSP includes
#include "emb_dsp/vox.h"
// Application includes
#include "call_led_control.h"
#include "mqtt/mqtt.h"

// TODO ++ Improve audio quality: Make a diagram of the audio processing chain with latency etc.
// TODO: + Implement adaptive VOX threshold based on ambient noise

/* ###### Private defines ###### */
#define SAMPLE_RATE_HZ 8000
#define AUDIO_BUFFER_SAMPLE_LEN 256 // Audio buffer len with 16 bit samples, WARNING: When changing the sample length, modify read- and write-functions accordingly

/* ###### Private functions ###### */
static void sd_to_speaker(bool incoming);

/* ###### Private variables ###### */

/* UDP link for audio stream. */
static WiFiUDP udp;
static const int UDP_PORT = 4210; // Standard UDO Port
static IPAddress remote_ip;       // IP adresse of remote intercom device

/* Hardware driver instances. */
static inmp441_drv_t mic_drv_dev;   // Microphone driver instance (INMP MEMS I2S)
static max98357a_drv_t spk_drv_dev; // Speaker driver instance
static rgb_led_drv_t rgb_led_dev;   // RGB LED for call status indication
static sd_drv_t sd_drv_in_dev;      // Audio file on SD card for incoming call
static sd_drv_t sd_drv_out_dev;     // Audio file on SD card for outgoing call

/* DSP algorithm instances. */
static vox_t vox_instance;                // Voice activity detection instance
static volatile bool role_sender = false; // Sending audio is only allowed when in sender role (half-duplex mode, managed via MQTT by roomie server).

/* ###### Public function implementation ###### */
void call_init_hardware()
{
    /* Audio Hardware Setup */
    const inmp441_drv_config_t mic_drv_config = {
        .port = I2S_MIC_PORT,
        .bck_pin = MIC_SCK,
        .ws_pin = MIC_WS,
        .data_in_pin = MIC_SD,
        .sample_rate = SAMPLE_RATE_HZ,
        .gain_shift = INMP441_DRV_GAIN_16X,
    };

    if (inmp441_drv_open(&mic_drv_dev, &mic_drv_config) != INMP441_DRV_OK)
    {
        // TODO: + Implement proper error handling and recovery
        return;
    }

    const max98357a_drv_config_t spk_drv_config = {
        .port = I2S_SPK_PORT,
        .bck_pin = SPK_SCK,
        .ws_pin = SPK_WS,
        .data_out_pin = SPK_SD,
        .gain_pin = SPK_GAIN_PIN,
        .high_gain = false, // Start with LOW gain to reduce noise
        .sample_rate = SAMPLE_RATE_HZ};

    if (max98357a_drv_open(&spk_drv_dev, &spk_drv_config) != MAX98357A_DRV_OK)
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
        .attack_threshold = 0.015f,
        .release_threshold = 0.010f,
        .attack_time_ms = 5.0f,
        .release_time_ms = 50.0f,
        .sample_rate = SAMPLE_RATE_HZ};

    if (vox_open(&vox_instance, &vox_config) != VOX_OK)
    {
        // TODO: + Implement proper error handling and recovery
        return;
    }
}

void call_init_network()
{
    /* Network Setup */
    udp.begin(UDP_PORT);
}

void call_loop()
{
    rgb_led_loop(&rgb_led_dev);

    // /* VOX processing - detect voice activity (always active for role switching) */
    // bool voice_active = vox_process_int16(&vox_instance, mic_udp_buffer, AUDIO_BUFFER_SAMPLE_LEN);

    // // Serial.println(vox_instance.smoothed_energy);
    // printf("%f\n", vox_instance.smoothed_energy);
    // // printf("%d\n", mic_udp_buffer[0]);

    // static bool last_voice_state = false;
    // if (voice_active != last_voice_state)
    // {
    //     if (voice_active)
    //     {
    //         // Serial.println("[VOX] Voice activity START - requesting sender role");
    //         mqtt_publish_voice_activity_start();
    //         mqtt_dispatch();
    //     }
    //     else
    //     {
    //         // Serial.println("[VOX] Voice activity STOP - releasing sender role");
    //         mqtt_publish_voice_activity_stop();
    //         mqtt_dispatch();
    //     }
    //     last_voice_state = voice_active;
    // }

    // TODO: +++ PTT: Let the MQTT broker decide which one is sender and receiver.

    static int16_t silence[AUDIO_BUFFER_SAMPLE_LEN] = {0};
    int16_t mic_udp_buffer[AUDIO_BUFFER_SAMPLE_LEN];

    if (role_sender == true)
    {
        /* SENDER MODE: Transmit microphone audio via UDP. */

        /* Read microphone. */
        inmp441_drv_read_256(&mic_drv_dev, mic_udp_buffer); // TODO: Handle error return

        /* Send PCM audio via network. */
        udp.beginPacket(remote_ip, UDP_PORT);
        udp.write((uint8_t *)mic_udp_buffer, sizeof(mic_udp_buffer));
        udp.endPacket();

        /* Mute speaker. */
        max98357a_drv_write_256(&spk_drv_dev, silence);
    }
    else
    {
        /* RECEIVER MODE: Receive and play audio via UDP */

        /* Read out complete UDP buffer to stay in sync, but play only the latest. */
        static int16_t latest_frame[AUDIO_BUFFER_SAMPLE_LEN];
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
            int16_t tmp[AUDIO_BUFFER_SAMPLE_LEN];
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
            max98357a_drv_write_256(&spk_drv_dev, latest_frame);
            have_frame = false;
        }
    }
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
    inmp441_drv_clear_dma_buffer(&mic_drv_dev);
    max98357a_drv_clear_dma_buffer(&spk_drv_dev);
    vox_reset(&vox_instance);
}

void call_flush_network_buffers()
{
    // Drain any pending UDP packets from the buffer
    while (udp.parsePacket() > 0)
    {
        uint8_t dump[512];
        udp.read((char *)dump, sizeof(dump));
    }
}

void call_reset_audio_files()
{
    sd_drv_seek(&sd_drv_in_dev, 0);
    sd_drv_seek(&sd_drv_out_dev, 0);
}

void call_set_role_sender()
{
    call_clear_audio_buffers();
    call_flush_network_buffers();
    role_sender = true;
}

void call_set_role_receiver()
{
    call_clear_audio_buffers();
    call_flush_network_buffers();
    role_sender = false;
}

void call_loopback_test()
{
    rgb_led_loop(&rgb_led_dev);

    /* Local loopback test: Record for 2 seconds, then playback */
    static bool loopback_recording = true;
    static bool loopback_playing = false;
    static uint32_t loopback_start_time = 0;
    static uint32_t loopback_record_count = 0;
    static uint32_t loopback_play_count = 0;

// Audio buffer for 2 seconds at 8kHz with 256 samples per frame
// 8000 samples/sec ÷ 256 samples/frame = ~31.25 frames/sec
// 2 seconds × 31.25 frames/sec = ~62.5 frames, round up to 64 frames
#define LOOPBACK_BUFFER_FRAMES 64
    static int16_t loopback_buffer[LOOPBACK_BUFFER_FRAMES][AUDIO_BUFFER_SAMPLE_LEN];

    if (loopback_start_time == 0)
    {
        loopback_start_time = millis();
        loopback_recording = true;
        loopback_playing = false;
        loopback_record_count = 0;
        loopback_play_count = 0;
        Serial.println("[LOOPBACK] Starting 2-second recording...");
    }

    uint32_t current_time = millis();

    if (loopback_recording && (current_time - loopback_start_time < 2000))
    {
        /* Recording phase: Store microphone input */
        int16_t mic_buffer[AUDIO_BUFFER_SAMPLE_LEN];
        (void)inmp441_drv_read_256(&mic_drv_dev, mic_buffer); // TODO: Handle error return

        // Store in circular buffer
        if (loopback_record_count < LOOPBACK_BUFFER_FRAMES)
        {
            memcpy(loopback_buffer[loopback_record_count], mic_buffer, sizeof(mic_buffer));
            loopback_record_count++;
        }

        // Debug: Check for sample rate accuracy
        static uint32_t last_time = 0;
        static int frame_count = 0;
        frame_count++;
        if (frame_count % 32 == 0)
        { // Every ~1 second at 31.25 fps
            uint32_t now = millis();
            if (last_time > 0)
            {
                float actual_fps = 32000.0 / (now - last_time);
                float actual_sample_rate = actual_fps * AUDIO_BUFFER_SAMPLE_LEN;
                Serial.printf("[TIMING] Target: 8000Hz, Actual: %.1fHz, Deviation: %.1f%%\n",
                              actual_sample_rate, (actual_sample_rate - 8000) / 80.0);
            }
            last_time = now;
        }

        // Mute speaker during recording to avoid feedback
        static int16_t silence[AUDIO_BUFFER_SAMPLE_LEN] = {0};
        max98357a_drv_write_256(&spk_drv_dev, silence);
    }
    else if (loopback_recording)
    {
        /* Switch to playback phase */
        loopback_recording = false;
        loopback_playing = true;
        loopback_start_time = current_time;
        loopback_play_count = 0;
        Serial.print("[LOOPBACK] Recording complete, captured ");
        Serial.print(loopback_record_count);
        Serial.println(" frames. Starting playback...");
    }

    if (loopback_playing && (current_time - loopback_start_time < 2000))
    {
        /* Playback phase: Play recorded audio */
        if (loopback_play_count < loopback_record_count)
        {
            max98357a_drv_write_256(&spk_drv_dev, loopback_buffer[loopback_play_count]);
            loopback_play_count++;
        }
        else
        {
            // Play silence if we've played all recorded frames
            static int16_t silence[AUDIO_BUFFER_SAMPLE_LEN] = {0};
            max98357a_drv_write_256(&spk_drv_dev, silence);
        }
    }
    else if (loopback_playing)
    {
        /* Test complete, reset for next cycle */
        loopback_playing = false;
        loopback_start_time = 0;
        Serial.println("[LOOPBACK] Playback complete. Test cycle finished.");
        Serial.println("[LOOPBACK] Ready for next test cycle...");
    }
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
    uint8_t read_sd_buffer[2 * AUDIO_BUFFER_SAMPLE_LEN];
    int16_t pcm_buffer[AUDIO_BUFFER_SAMPLE_LEN];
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

    // Store last valid buffer for potential replay on partial reads
    static int16_t last_valid_buffer[AUDIO_BUFFER_SAMPLE_LEN] = {0};

    if (bytes_read > 0)
    {
        // Only process if we have a full buffer to avoid audio artifacts from partial reads
        if (bytes_read == sizeof(read_sd_buffer))
        {
            // Convert raw bytes to int16_t samples (assuming little-endian format)
            memcpy(pcm_buffer, read_sd_buffer, sizeof(read_sd_buffer));
            // Store this valid buffer for potential replay
            memcpy(last_valid_buffer, pcm_buffer, sizeof(pcm_buffer));
            max98357a_drv_write_256(&spk_drv_dev, pcm_buffer);
        }
        else
        {
            // Partial read detected - repeat the last valid buffer to avoid gaps
            // This prevents noise from zero-padding
            max98357a_drv_write_256(&spk_drv_dev, last_valid_buffer);
        }
    }
}
