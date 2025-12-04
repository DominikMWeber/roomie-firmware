#include <Arduino.h>
#include <WiFi.h>
//
#include "fsm/fsm.h"
#include "fsm/fsm_actions.h"
#include "mqtt/mqtt.h"
#include "wifi_manager/wifi_manager.h"
#include "credentials.h"
#include "peripheral_config.h"
#include "call/call.h"
#include "btn_drv.h"

// TODO: ++ Check driver lib modules for interoperability, refactor them if neccessary
// TODO: ++ Check drivers for thread safety
// TODO: + Rebranding from 'Intercom' to 'roomie' (MQTT messages, HA, ...)
// TODO: + Sketch Peripheral block diagram
// TODO: + Add ressource dependencies to driver modules
// TODO: ++ Streamline code: Check for unneccessary includes, check coding guidelines according to BARR2018 etc., check size_t and datatypes.

/* FSM */
static fsm_state_id_t fsm_state;

/* Buttons */
static btn_drv_t green_button;
static btn_drv_t red_button;

/* Network */
enum ConnectStep
{
  CONNECT_STEP_WIFI,
  CONNECT_STEP_MQTT,
  CONNECT_STEP_DONE
};
static ConnectStep connect_step = CONNECT_STEP_WIFI;

void network_connection_watchdog()
{
  static bool was_connected = true;
  bool wifi_ok = (WiFi.status() == WL_CONNECTED);
  bool mqtt_ok = mqtt_is_connected();

  if ((!wifi_ok || !mqtt_ok) && was_connected)
  {
    fsm_event_t evt = {.sig = CONN_NO_CONN_SIG, .from_local = true};
    fsm_dispatch(&evt);
    was_connected = false;
  }

  if (wifi_ok && mqtt_ok)
  {
    was_connected = true;
  }
}

void handle_connect_state()
{
  switch (connect_step)
  {
  case CONNECT_STEP_WIFI:
    if (wifi_connect())
    {
      connect_step = CONNECT_STEP_MQTT;
    }
    // else: keep trying, nothing blocks
    break;

  case CONNECT_STEP_MQTT:
    if (mqtt_connect())
    {
      connect_step = CONNECT_STEP_DONE;
      Serial.println("WiFi and MQTT connected.");
      fsm_event_t evt = {.sig = CONN_ESTABLISHED_SIG, .from_local = true};
      fsm_dispatch(&evt);
    }
    // else: keep trying, nothing blocks
    break;

  case CONNECT_STEP_DONE:
    // Connection established, nothing to do
    break;
  }
}

void poll_system_events()
{
  /* Poll remote events. */
  mqtt_poll_fsm_events();

  /* Poll local button events with edge detection (per-instance helpers). */
  if (BTN_DRV_PRESSED_DEV(&green_button))
  {
    /* Trigger both possible events (accept and request) since the FSM ignores irrelevant events. */
    fsm_event_t fsm_event_accept = {.sig = HOST_ACCEPT_SIG, .from_local = true};
    fsm_event_t fsm_event_request = {.sig = HOST_REQUEST_SIG, .from_local = true};

    fsm_dispatch(&fsm_event_accept);
    fsm_dispatch(&fsm_event_request);
  }

  if (BTN_DRV_RELEASED_DEV(&red_button))
  {
    fsm_event_t fsm_event_reject = {.sig = HOST_REJECT_SIG, .from_local = true};
    fsm_dispatch(&fsm_event_reject);
  }
}

/* Init function will be called by the FSM at startup */
void fsm_handle_init()
{
  Serial.begin(115200);

  /* ===== Button setup with debouncing driver. ===== */
  // Configure green button (active low - pressed = GND)
  btn_drv_config_t green_cfg = {
      .gpio_pin = BTN_GREEN,
      .active_low = true,
      .pull_mode = BTN_DRV_INPUT_PULLUP};

  // Configure red button (active low - pressed = GND)
  btn_drv_config_t red_cfg = {
      .gpio_pin = BTN_RED,
      .active_low = true,
      .pull_mode = BTN_DRV_INPUT_PULLUP};

  if (btn_drv_open(&green_button, &green_cfg) != BTN_DRV_OK)
  {
    Serial.println("Failed to initialize green button");
  }

  if (btn_drv_open(&red_button, &red_cfg) != BTN_DRV_OK)
  {
    Serial.println("Failed to initialize red button");
  }

  // TODO: ++ Check if its better to init all drivers together here rather than in application modules

  call_init_hardware(); // UDP + hardware drivers

  Serial.println("Audio Passthrough Ready");
}

void setup()
{
  fsm_actions_register_actions(); // Register FSM callbacks.
  fsm_init();                     // After all callbacks have been registered, initialize FSM.
}

void loop()
{
  /* Check WiFi and MQTT connection and inform FSM if connection was lost. */
  network_connection_watchdog();

  /* Update button debouncing. */
  btn_drv_update_debounce();

  mqtt_dispatch(); // Publish pending MQTT messages to broker.

  /* Poll for events and dispatch FSM */
  poll_system_events();

  // call_loopback_test(); // NOTE: Use this for local loopback on one device; comment out call_loop() then.

  /* Execute actions according to current state. */
  fsm_state = fsm_get_state();

  switch (fsm_state)
  {
  case FSM_STATE_INIT:
  {
    // TODO: Put network inits here
    // Massive TODO: WIFI HAS TO BE CONNECTED BEFORE TRYING TO CONNECT TO THE MQTT OR UDP OR ANYTHING!
    // TODO: Separate HW and Network init, provide network init functions
    // TODO: Wifi connect is missing here
    // mqtt_init_network();
    // call_init_network();
    break;
  }
  case FSM_STATE_CONNECT:
  {
    handle_connect_state();
    break;
  }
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
