#include <Arduino.h>
#include <WiFi.h>
#include <WiFiUdp.h>
//
#include "fsm/fsm.h"
#include "mic_drv.h"
#include "spk_drv.h"
#include "credentials.h"

#define MIC_WS 15
#define MIC_SD 32
#define MIC_SCK 14

#define SPK_WS 22
#define SPK_SD 25
#define SPK_SCK 26

#define SAMPLE_RATE 8000
#define I2S_MIC_PORT I2S_NUM_0
#define I2S_SPK_PORT I2S_NUM_1

static void fsm_handle_init();

/* Driver instances */
static mic_drv_t mic_drv_dev;
static spk_drv_t spk_drv_dev;

IPAddress remoteIP(192, 168, 178, 71);
IPAddress leftNodeIP(192, 168, 178, 85);
IPAddress rightNodeIP(192, 168, 178, 87);

const int UDP_PORT = 4210;

const int BUTTON_GREEN_PIN = 0; // TODO
const int BUTTON_RED_PIN = 2;

WiFiUDP udp;

fsm_callbacks_t fsm_callbacks = {
    .on_init = fsm_handle_init,
};

/* Init function will be called the FSM (finite state machine) at startup */
static void fsm_handle_init()
{
  Serial.begin(115200);

  /* ===== Button setup. ===== */
  // TODO: write button driver with debouncing
  // pinMode(BUTTON_GREEN_PIN, INPUT_PULLUP);
  // pinMode(BUTTON_RED_PIN, INPUT_PULLUP);

  /* ===== Wifi and UDP setup. ===== */
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  while (WiFi.status() != WL_CONNECTED)
    delay(500);
  Serial.println("WiFi connected");

  udp.begin(UDP_PORT);
  Serial.println("UDP started.");

  /* ===== Microphone setup. ===== */
  const mic_drv_config_t mic_drv_config = {
      .port = I2S_MIC_PORT,
      .bck_pin = MIC_SCK,
      .ws_pin = MIC_WS,
      .data_in_pin = MIC_SD,
      .sample_rate = SAMPLE_RATE};

  // TODO: Check for error codes.
  mic_drv_open(&mic_drv_dev, &mic_drv_config);
  //

  /* ===== Speaker setup. ===== */
  const spk_drv_config_t spk_drv_config = {
      .port = I2S_SPK_PORT,
      .channel = I2S_CHANNEL_FMT_ALL_LEFT, // TODO. I2S channel description should be encapsulated in the driver module
      .bck_pin = SPK_SCK,
      .ws_pin = SPK_WS,
      .data_out_pin = SPK_SD,
      .sample_rate = SAMPLE_RATE};

  // TODO: Check for error codes.
  spk_drv_open(&spk_drv_dev, &spk_drv_config);
  //
  Serial.println("Audio Passthrough Ready");
}

void setup()
{
  fsm_register_callbacks(&fsm_callbacks);
  fsm_init();
}

void loop()
{
  /* Read microphone */
  int16_t mic_udp_buffer[256];
  mic_drv_read_256(&mic_drv_dev, mic_udp_buffer);

  // === Send over UDP ===
  // leftNode > rightNode
  // udp.beginPacket(rightNodeIP, UDP_PORT);
  // udp.write((uint8_t *)mic_udp_buffer, sizeof(mic_udp_buffer));
  // udp.endPacket();

  // rightNode > leftNode
  udp.beginPacket(leftNodeIP, UDP_PORT);
  udp.write((uint8_t *)mic_udp_buffer, sizeof(mic_udp_buffer));
  udp.endPacket();

  int packetSize = udp.parsePacket();

  if (udp.remoteIP() == WiFi.localIP())
  {
    // Skip self-received packet
    return;
  }

  if (packetSize > 0)
  {
    int16_t recv_buffer[256];
    udp.read((char *)recv_buffer, sizeof(recv_buffer));

    /* Write to speaker */
    spk_drv_write_256_to_512(&spk_drv_dev, recv_buffer);
  }

  // Read buttons
  // int buttonStateGreen = digitalRead(BUTTON_GREEN_PIN);
  // int buttonStateRed = digitalRead(BUTTON_RED_PIN);

  // if (buttonStateGreen == LOW)
  // {
  //   Serial.println("Button Green pressed!");
  // }

  // if (buttonStateRed == LOW)
  // {
  //   Serial.println("Button Red pressed!");
  // }
}
