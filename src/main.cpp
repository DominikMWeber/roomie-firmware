#include <Arduino.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include <string.h>
//
#include "fsm/fsm.h"
#include "fsm/fsm_actions.h"
#include "mqtt/mqtt.h"
#include "mic_drv.h"
#include "spk_drv.h"
#include "credentials.h"

/* Mic and speaker drivers */
#define MIC_WS 15
#define MIC_SD 32
#define MIC_SCK 14

#define SPK_WS 22
#define SPK_SD 25
#define SPK_SCK 26

#define SAMPLE_RATE 8000
#define I2S_MIC_PORT I2S_NUM_0
#define I2S_SPK_PORT I2S_NUM_1

static mic_drv_t mic_drv_dev;
static spk_drv_t spk_drv_dev;

/* Wifi / UDP */
WiFiUDP udp;
const int UDP_PORT = 4210;

// IPAddress remoteIP(192, 168, 178, 71); // PC
IPAddress leftNodeIP(192, 168, 178, 85);
IPAddress rightNodeIP(192, 168, 178, 87);

/* Buttons */
const int BUTTON_GREEN_PIN = 19;
const int BUTTON_RED_PIN = 18;
volatile bool green_button_pressed = false;
volatile bool red_button_pressed = false;

void IRAM_ATTR handleGreenButtonInterrupt()
{
  green_button_pressed = true;
}

void IRAM_ATTR handleRedButtonInterrupt()
{
  red_button_pressed = true;
}

void event_adapter_poll()
{
  mqtt_poll_fsm_events();

  if (green_button_pressed)
  {
    // Serial.println("Button Green pressed!");
    green_button_pressed = false;

    /* Trigger both possible events since the FSM ignores irrelevant events. */
    fsm_event_t fsm_event_accept = {.sig = HOST_ACCEPT_SIG, .from_local = true};
    fsm_event_t fsm_event_request = {.sig = HOST_REQUEST_SIG, .from_local = true};

    fsm_dispatch(&fsm_event_accept);
    fsm_dispatch(&fsm_event_request);
  }

  if (red_button_pressed)
  {
    // Serial.println("Button Red pressed!");
    red_button_pressed = false;
    fsm_event_t fsm_event_reject = {.sig = HOST_REJECT_SIG, .from_local = true};
    fsm_dispatch(&fsm_event_reject);
  }
}

/* Init function will be called by the FSM at startup */
// TODO: move this to fsm_actions module (after all other modules are ready)
void fsm_handle_init()
{
  Serial.begin(115200);

  /* ===== Button setup. ===== */
  // TODO: write button driver with debouncing
  pinMode(BUTTON_GREEN_PIN, INPUT_PULLUP);
  pinMode(BUTTON_RED_PIN, INPUT_PULLUP);

  attachInterrupt(digitalPinToInterrupt(BUTTON_GREEN_PIN), handleGreenButtonInterrupt, FALLING);
  attachInterrupt(digitalPinToInterrupt(BUTTON_RED_PIN), handleRedButtonInterrupt, RISING);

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

  // TODO: Check for relevant error codes in firmware.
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

  /* ===== MQTT setup. ===== */
  mqtt_init();

  Serial.println("Audio Passthrough Ready");
}

void setup()
{
  fsm_actions_register_actions(); // Register FSM callbacks.
  fsm_init();                     // After all callbacks have been registered, initialize FSM.
}

void loop()
{
  // MQTT code
  if (!mqtt_is_connected())
  {
    mqtt_reconnect();
  }
  mqtt_dispatch();

  // Poll for events and dispatch statemachine.
  event_adapter_poll();

  // Serial.println(fsm_get_state());
  static fsm_state_id_t fsm_state;
  fsm_state = fsm_get_state();

  switch (fsm_state)
  {
  case FSM_STATE_READY:
  {
    break;
  }
  case FSM_STATE_INCOMING:
  {
    break;
  }
  case FSM_STATE_DURING_CALL:
  {
    /* Read microphone */
    // int16_t mic_udp_buffer[256];
    // mic_drv_read_256(&mic_drv_dev, mic_udp_buffer);

    // === Send over UDP ===
    // leftNode > rightNode
    // udp.beginPacket(rightNodeIP, UDP_PORT);
    // udp.write((uint8_t *)mic_udp_buffer, sizeof(mic_udp_buffer));
    // udp.endPacket();

    // rightNode > leftNode
    // udp.beginPacket(leftNodeIP, UDP_PORT);
    // udp.write((uint8_t *)mic_udp_buffer, sizeof(mic_udp_buffer));
    // udp.endPacket();

    // int packetSize = udp.parsePacket();

    // if (udp.remoteIP() == WiFi.localIP())
    // {
    //   // Skip self-received packet
    //   return;
    // }

    // if (packetSize > 0)
    // {
    //   int16_t recv_buffer[256];
    //   udp.read((char *)recv_buffer, sizeof(recv_buffer));

    //   /* Write to speaker */
    //   spk_drv_write_256_to_512(&spk_drv_dev, recv_buffer);
    // }
    break;
  }
  case FSM_STATE_OUTGOING:
  {
    break;
  }
  }
}
