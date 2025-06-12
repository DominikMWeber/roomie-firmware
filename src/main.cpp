#include <Arduino.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include <PubSubClient.h>
//
#include "fsm/fsm.h"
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

IPAddress myIP;
char myIPchar[16];
// IPAddress remoteIP(192, 168, 178, 71); // PC
IPAddress leftNodeIP(192, 168, 178, 85);
IPAddress rightNodeIP(192, 168, 178, 87);

/* MQTT */
const char *mqtt_server = "192.168.178.81"; // IP of HA / MQTT broker
const int mqtt_port = 1883;

const char *calling_topic = "intercom/calling";
const char *accept_topic = "intercom/accept";
const char *reject_topic = "intercom/reject";

WiFiClient wifi_client;
PubSubClient mqtt_client(wifi_client);

/* Buttons */
const int BUTTON_GREEN_PIN = 19;
const int BUTTON_RED_PIN = 18;
volatile bool green_button_pressed = false;
volatile bool red_button_pressed = false;

/* FSM */
static void fsm_handle_init();
static void fsm_handle_incoming_entry();
static void fsm_handle_incoming_exit();
static void fsm_handle_incoming_to_ready();
static void fsm_handle_outgoing_entry();
static void fsm_handle_outgoing_exit();
static void fsm_handle_outgoing_to_ready();

fsm_callbacks_t fsm_callbacks = {
    .on_init = fsm_handle_init,
    .on_incoming_entry = fsm_handle_incoming_entry,
    .on_incoming_exit = fsm_handle_incoming_exit,
    .on_incoming_to_ready = fsm_handle_incoming_to_ready,
    .on_outgoing_entry = fsm_handle_outgoing_entry,
    .on_outgoing_exit = fsm_handle_outgoing_exit,
    .on_outgoing_to_ready = fsm_handle_outgoing_to_ready};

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
    break;
  }
  case FSM_STATE_OUTGOING:
  {
    break;
  }
  }

  if (green_button_pressed)
  {
    // Serial.println("Button Green pressed!");
    green_button_pressed = false;

    /* Trigger both possible events since the FSM ignores irrelevant events. */
    fsm_event_t fsm_event_accept = {.sig = HOST_ACCEPT_SIG};
    fsm_event_t fsm_event_request = {.sig = HOST_REQUEST_SIG};

    fsm_dispatch(&fsm_event_accept);
    fsm_dispatch(&fsm_event_request);
  }

  if (red_button_pressed)
  {
    // Serial.println("Button Red pressed!");
    red_button_pressed = false;
    fsm_event_t fsm_event_reject = {.sig = HOST_REJECT_SIG};
    fsm_dispatch(&fsm_event_reject);
  }
}

void mqtt_callback(char *topic, byte *message, unsigned int length)
{
  // TODO.
}

void mqtt_reconnect()
{
  while (!mqtt_client.connected())
  {
    Serial.print("Attempting MQTT connection...");

    if (mqtt_client.connect("ESP32Intercom", MQTT_USER, MQTT_PASSWORD))
    {
      Serial.println("MQTT connected!");
      // client.subscribe(state_topic);
    }
    else
    {
      Serial.print("failed, rc=");
      Serial.print(mqtt_client.state());
      Serial.println(" try again in 2s");
      delay(2000);
    }
  }
}

/* Init function will be called by the FSM at startup */
static void fsm_handle_init()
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

  myIP = WiFi.localIP();
  myIP.toString().toCharArray(myIPchar, 16);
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

  /* ===== MQTT setup. ===== */
  mqtt_client.setServer(mqtt_server, mqtt_port);
  mqtt_client.setCallback(mqtt_callback);

  Serial.println("Audio Passthrough Ready");
}

static void fsm_handle_incoming_entry()
{
  Serial.println("Entering state: Incoming");

  // TODO:
  // Start Ringing
}

static void fsm_handle_incoming_exit()
{
  Serial.println("Exiting state: Incoming");

  // TODO:
  // Stop Ringing.
}

static void fsm_handle_incoming_to_ready()
{
  Serial.println("Transition: Incoming > Ready");

  /* Send MQTT notification for rejecting to server */
  // TODO: Is it a problem that this function is also called when the MQTT server triggers the transition?
  // Perhaps it's better to put this code in the main loop alongside with triggering the fsm event, so that
  // the MQTT server does not receive an event which itself triggered.
  // or do something like this even better: (ChatGPT: 12.06.)
  /*
typedef struct {
  fsm_signal_t sig;
  bool from_remote;
} fsm_event_t;
 */
  /*case HOST_REJECT_SIG:
case PEER_REJECT_SIG:
{
    if (fsm_cb && fsm_cb->on_incoming_to_ready)
        fsm_cb->on_incoming_to_ready(e->from_remote);  // pass info forward

    status = TRAN(fsm_state_ready, FSM_STATE_READY);
    break;
}
 */
  /*static void fsm_handle_incoming_to_ready(bool from_remote)
  {
    Serial.println("Transition: Incoming > Ready");

    if (!from_remote)
    {
      mqtt_client.publish(reject_topic, myIPchar);
    }
  }*/
  mqtt_client.publish(reject_topic, myIPchar);
}

static void fsm_handle_outgoing_entry()
{
  Serial.println("Entering state: Outgoing");

  /* Send MQTT notification for outgoing call to server */
  mqtt_client.publish(calling_topic, myIPchar);

  // TODO:
  // Start Ringing.
}

static void fsm_handle_outgoing_exit()
{
  Serial.println("Exiting state: Outgoing");

  // TODO:
  // Stop ringing.
}

static void fsm_handle_outgoing_to_ready()
{
  Serial.println("Transition: Outgoing > Ready");

  /* Send MQTT notification for rejecting to server */
  // TODO: Is it a problem that this function is also called when the MQTT server triggers the transition?
  // Perhaps it's better to put this code in the main loop alongside with triggering the fsm event, so that
  // the MQTT server does not receive an event which itself triggered.
  // TODO. see above
  mqtt_client.publish(reject_topic, myIPchar);
}

void setup()
{
  fsm_register_callbacks(&fsm_callbacks);
  fsm_init();
}

void loop()
{
  // MQTT code
  if (!mqtt_client.connected())
  {
    mqtt_reconnect();
  }
  mqtt_client.loop();

  // Poll for events and dispatch statemachine.
  event_adapter_poll();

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
}
