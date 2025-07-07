/* ###### Includes ###### */
#include "call.h"
//
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include "hw_config.h"
#include "mic_drv.h"
#include "spk_drv.h"
#include "rgb_led_drv.h"
#include "call_led_control.h"

/* ###### Private defines ###### */
#define SAMPLE_RATE 8000
#define I2S_MIC_PORT I2S_NUM_0
#define I2S_SPK_PORT I2S_NUM_1

/* ###### Private functions ###### */

/* ###### Private variables ###### */

// UDP link for audio stream.
static WiFiUDP udp;
static const int UDP_PORT = 4210;
static IPAddress remote_ip; // Remote intercom device.

// Hardware drivers.
static mic_drv_t mic_drv_dev;     // Microphone.
static spk_drv_t spk_drv_dev;     // Speaker.
static rgb_led_drv_t rgb_led_dev; // RGB led.

/* ###### Public function implementation ###### */
void call_init()
{
    /* UDP setup. */
    udp.begin(UDP_PORT);
    Serial.println("UDP started.");

    /* Microphone setup. */
    const mic_drv_config_t mic_drv_config = {
        .port = I2S_MIC_PORT,
        .bck_pin = MIC_SCK,
        .ws_pin = MIC_WS,
        .data_in_pin = MIC_SD,
        .sample_rate = SAMPLE_RATE};

    // TODO: Check for relevant error codes in firmware.
    mic_drv_open(&mic_drv_dev, &mic_drv_config);

    /* Speaker setup. */
    const spk_drv_config_t spk_drv_config = {
        .port = I2S_SPK_PORT,
        .channel = I2S_CHANNEL_FMT_ALL_LEFT, // TODO. I2S channel description should be encapsulated in the driver module
        .bck_pin = SPK_SCK,
        .ws_pin = SPK_WS,
        .data_out_pin = SPK_SD,
        .sample_rate = SAMPLE_RATE};

    // TODO: Check for relevant error codes in firmware.
    spk_drv_open(&spk_drv_dev, &spk_drv_config);

    /* RGB LED setup. */
    const rgb_led_drv_config_t rgb_led_config = {
        .red_pin = RGB_LED_RED_PIN,
        .green_pin = RGB_LED_GREEN_PIN,
        .blue_pin = RGB_LED_BLUE_PIN};

    // TODO: Check for relevant error codes in firmware.
    rgb_led_open(&rgb_led_dev, &rgb_led_config);
}

void call_loop()
{
    // TODO: Check all if's for proper conditions
    if (remote_ip)
    {
        /* Read microphone and write to UDP port. */
        int16_t mic_udp_buffer[256];
        mic_drv_read_256(&mic_drv_dev, mic_udp_buffer);

        udp.beginPacket(remote_ip, UDP_PORT);
        udp.write((uint8_t *)mic_udp_buffer, sizeof(mic_udp_buffer));
        udp.endPacket();

        int packetSize = udp.parsePacket();

        if (udp.remoteIP() == WiFi.localIP())
        {
            /* Skip self-received packet */
            return;
        }

        if (packetSize > 0)
        {
            /* Read from UDP port and write to speaker. */
            int16_t recv_buffer[256];
            udp.read((char *)recv_buffer, sizeof(recv_buffer));

            spk_drv_write_256_to_512(&spk_drv_dev, recv_buffer);
        }
    }

    rgb_led_loop(&rgb_led_dev);
}

void call_incoming_loop()
{
    rgb_led_loop(&rgb_led_dev);

    // TODO: Implement ringing
}

void call_outgoing_loop()
{
    rgb_led_loop(&rgb_led_dev);

    // TODO: Implement ringing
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

/* ###### Private functions implementation ###### */
