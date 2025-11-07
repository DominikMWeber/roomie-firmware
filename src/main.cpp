#include <Arduino.h>
#include <WiFi.h>
//
#include "fsm/fsm.h"
#include "fsm/fsm_actions.h"
#include "mqtt/mqtt.h"
#include "credentials.h"
#include "peripheral_config.h"
#include "call/call.h"

// TODO: ++ Check driver lib modules for interoperability, refactor them if neccessary
// TODO: + Rebranding from 'Intercom' to 'roomie' (MQTT messages, HA, ...)
// TODO: + Sketch Peripheral block diagram
// TODO: + Add ressource dependencies to driver modules
// TODO: ++ Streamline code: Check for unneccessary includes, check coding guidelines according to BARR2018 etc., check size_t and datatypes.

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

  WiFi.setSleep(false); // Disable power saving, reduces UDP latency

  Serial.println("WiFi connected");
}

static void wifi_reconnect()
{
  WiFi.disconnect();
  delay(100);

  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 10000) // Try for 10 seconds.
  {
    delay(500);
    Serial.print(".");
  }

  if (WiFi.status() == WL_CONNECTED)
  {
    Serial.println("WiFi reconnected.");
  }
  else
  {
    Serial.println("WiFi reconnect failed.");
  }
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
// TODO: + Move this code to fsm_actions module (after all other modules are complete)
void fsm_handle_init()
{
  Serial.begin(115200);

  /* ===== Button setup. ===== */
  // TODO: ++ write button driver with debouncing logic
  pinMode(BTN_GREEN, INPUT_PULLUP);
  pinMode(BTN_RED, INPUT_PULLUP);

  attachInterrupt(digitalPinToInterrupt(BTN_GREEN), handleGreenButtonInterrupt, FALLING);
  attachInterrupt(digitalPinToInterrupt(BTN_RED), handleRedButtonInterrupt, RISING);

  // TODO: ++ Check if its better to init all drivers together here rather than in application modules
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
    return;
  }

  /* Maintain MQTT link. */
  if (!mqtt_is_connected())
  {
    // TODO: ++ This function shouldn't block completely, since the issue for not connecting to MQTT server could be Wifi too, see Wifi code above
    mqtt_reconnect();
  }
  mqtt_dispatch(); // Publish pending MQTT messages to broker.

  /* Poll for events and dispatch FSM */
  poll_system_events();

  /* Execute actions according to current state. */
  fsm_state = fsm_get_state();

  call_loopback_test(); // Temporary: Use loopback test instead of normal call

  switch (fsm_state)
  {
  case FSM_STATE_READY:
  {
    // Wait for a call.
    break;
  }
  case FSM_STATE_INCOMING:
  {
    call_incoming_loop();
    break;
  }
  case FSM_STATE_DURING_CALL:
  {
    break;
  }
  case FSM_STATE_OUTGOING:
  {
    call_outgoing_loop();
    break;
  }
  }
}
