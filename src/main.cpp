#include <Arduino.h>
#include <WiFi.h>
//
#include "fsm/fsm.h"
#include "fsm/fsm_actions.h"
#include "mqtt/mqtt.h"
#include "credentials.h"
#include "hw_config.h"
#include "call/call.h"

// TODO: Rebranding from 'Intercom' to 'roomie' (MQTT messages, HA, ...)
// TODO: Sketch Peripheral block diagram
// TODO: Add ressource dependencies to driver modules

static fsm_state_id_t fsm_state;

/* Buttons */
volatile bool green_button_pressed = false;
volatile bool red_button_pressed = false;

static void wifi_init()
{
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  while (WiFi.status() != WL_CONNECTED)
  {
    delay(500);
  }

  Serial.println("WiFi connected");
}

static void wifi_reconnect()
{
  // TODO: Implement wifi reconnect
  delay(2000);
}

void IRAM_ATTR handleGreenButtonInterrupt()
{
  green_button_pressed = true;
}

void IRAM_ATTR handleRedButtonInterrupt()
{
  red_button_pressed = true;
}

void poll_system_events()
{
  /* Poll remote events. */
  mqtt_poll_fsm_events();

  /* Poll local events. */
  if (green_button_pressed)
  {
    // Serial.println("Button Green pressed!");
    green_button_pressed = false;

    /* Trigger both possible events (accept and request) since the FSM ignores irrelevant events. */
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
// TODO: Move this code to fsm_actions module (after all other modules are complete)
void fsm_handle_init()
{
  Serial.begin(115200);

  /* ===== Button setup. ===== */
  // TODO: write button driver with debouncing logic
  pinMode(BTN_GREEN, INPUT_PULLUP);
  pinMode(BTN_RED, INPUT_PULLUP);

  attachInterrupt(digitalPinToInterrupt(BTN_GREEN), handleGreenButtonInterrupt, FALLING);
  attachInterrupt(digitalPinToInterrupt(BTN_RED), handleRedButtonInterrupt, RISING);

  wifi_init(); // WiFi only
  call_init(); // UDP + hardware drivers
  mqtt_init(); // MQTT only

  Serial.println("Audio Passthrough Ready");
}

void setup()
{
  fsm_actions_register_actions(); // Register FSM callbacks.
  fsm_init();                     // After all callbacks have been registered, initialize FSM.
}

void loop()
{
  /* Maintain WiFi connection. */
  if (WiFi.status() != WL_CONNECTED)
  {
    wifi_reconnect();
    return; // TODO: is returning neccessary here? ...after wifi_reconnect() the connection should be established, right?
  }

  /* Maintain MQTT link. */
  if (!mqtt_is_connected())
  {
    mqtt_reconnect();
  }
  mqtt_dispatch(); // Publish pending MQTT messages to broker.

  /* Poll for events and dispatch FSM */
  poll_system_events();

  /* Execute actions according to current state. */
  fsm_state = fsm_get_state();

  switch (fsm_state)
  {
  case FSM_STATE_READY:
  {
    break;
  }
  case FSM_STATE_INCOMING:
  {
    call_incoming_loop();
    break;
  }
  case FSM_STATE_DURING_CALL:
  {
    call_loop();
    break;
  }
  case FSM_STATE_OUTGOING:
  {
    call_outgoing_loop();
    break;
  }
  }
}
