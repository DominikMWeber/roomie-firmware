#include <Arduino.h>
#include <WiFi.h>
//
#include "main.h"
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
// TODO: ++ Add connection manager module.

/* FSM */
static fsm_state_id_t fsm_state;

/* Buttons */
static btn_drv_t green_button;
static btn_drv_t red_button;

/* Network */
enum ConnectStep // Connection order has to be: 1. WiFi, 2. UDP/MQTT init (only on startup), 3. MQTT connect to server
{
  CONNECT_STEP_WIFI,
  CONNECT_STEP_INIT_MODULES,
  CONNECT_STEP_MQTT,
  CONNECT_STEP_DONE
};

static ConnectStep connect_step = CONNECT_STEP_WIFI;
static bool network_modules_initialized = false;

void network_connection_watchdog()
{
  static bool was_connected = true;

  bool wifi_ok = (WiFi.status() == WL_CONNECTED);
  bool mqtt_ok = mqtt_is_connected();

  if ((!wifi_ok || !mqtt_ok) && was_connected)
  {
    /* Inform FSM that network connection was lost. */
    fsm_event_t evt = {.sig = CONN_NO_CONN_SIG, .from_local = true};
    fsm_dispatch(&evt);

    was_connected = false;
  }

  if (wifi_ok && mqtt_ok)
  {
    was_connected = true;
  }
}

void connect_loop()
{
  switch (connect_step)
  {
  case CONNECT_STEP_WIFI:
  {
    if (wifi_connect())
    {
      if (network_modules_initialized)
      {
        connect_step = CONNECT_STEP_MQTT;
      }
      else
      {
        connect_step = CONNECT_STEP_INIT_MODULES;
      }
    }
    // else: keep trying, nothing blocks
    break;
  }

  case CONNECT_STEP_INIT_MODULES:
  {
    mqtt_init_network();
    call_init_network();
    network_modules_initialized = true;
    connect_step = CONNECT_STEP_MQTT;
    break;
  }

  case CONNECT_STEP_MQTT:
  {
    if (mqtt_connect())
    {
      connect_step = CONNECT_STEP_DONE;
      Serial.println("WiFi and MQTT connected.");

      fsm_event_t evt = {.sig = CONN_ESTABLISHED_SIG, .from_local = true};
      fsm_dispatch(&evt);
    }
    // else: keep trying, nothing blocks
    break;
  }

  case CONNECT_STEP_DONE:
  {
    // Connection established, nothing to do
    break;
  }
  }
}

void reset_connect_step()
{
  connect_step = CONNECT_STEP_WIFI;
}

void poll_button_events()
{
  /* Read edges once, reading the edge consumes it. */
  btn_drv_edge_t green_edges = btn_drv_get_edges(&green_button);
  btn_drv_edge_t red_edges = btn_drv_get_edges(&red_button);

  if (green_edges.pressed_edge)
  {
    fsm_event_t acc = {.sig = HOST_ACCEPT_SIG, .from_local = true};
    fsm_dispatch(&acc);

    fsm_event_t req = {.sig = HOST_REQUEST_SIG, .from_local = true};
    fsm_dispatch(&req);
  }

  if (red_edges.released_edge)
  {
    fsm_event_t rej = {.sig = HOST_REJECT_SIG, .from_local = true};
    fsm_dispatch(&rej);
  }

  /* Push-to-Talk only during a call */
  if (fsm_state == FSM_STATE_DURING_CALL)
  {
    if (green_edges.pressed_edge)
    {
      mqtt_publish_request_sender_role(); // TODO: Move this somewhere else
    }
    if (green_edges.released_edge)
    {
      mqtt_publish_release_sender_role(); // TODO: Move this somewhere else
    }
    mqtt_dispatch(); // TODO: Move this somewhere else
  }
}

/* NOTE: Init function will be called by the FSM at system startup. */
void fsm_handle_init()
{
  Serial.begin(115200);

  /* Initialize button drivers */
  btn_drv_config_t green_cfg = {
      .gpio_pin = BTN_GREEN,
      .active_low = true,
      .pull_mode = BTN_DRV_INPUT_PULLUP};

  btn_drv_config_t red_cfg = {
      .gpio_pin = BTN_RED,
      .active_low = true,
      .pull_mode = BTN_DRV_INPUT_PULLUP};

  btn_drv_open(&green_button, &green_cfg); // TODO: Check error codes
  btn_drv_open(&red_button, &red_cfg);     // TODO: Check error codes

  /* Initialize hardware drivers */
  call_init_hardware();

  Serial.println("Hardware drivers initialized.");
}

void setup()
{
  fsm_actions_register_actions(); // Register FSM callbacks.
  fsm_init();                     // After all callbacks have been registered, initialize FSM.
}

void loop()
{
  /* Execute actions according to current state. */
  fsm_state = fsm_get_state();

  /* Update button debouncing and poll button events - always safe, hardware is always initialized after startup. */
  btn_drv_update_debounce();
  poll_button_events();

  switch (fsm_state)
  {
  case FSM_STATE_INIT:
  {
    // Nothing to do - FSM handles init
    break;
  }

  case FSM_STATE_CONNECT:
  {
    connect_loop();
    // Don't do MQTT operations or watchdog here
    break;
  }

  case FSM_STATE_READY:
  case FSM_STATE_INCOMING:
  case FSM_STATE_DURING_CALL:
  case FSM_STATE_OUTGOING:
  {
    /* Check if WiFi and MQTT are still up - only when we expect them to be. */
    network_connection_watchdog();

    /* Publish pending MQTT messages to broker. */
    mqtt_dispatch();

    /* Poll for remote MQTT events. */
    mqtt_poll_fsm_events();

    /* Execute state-specific behavior. */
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
      call_loop();
      break;
    }
    case FSM_STATE_OUTGOING:
    {
      call_outgoing_loop();
      break;
    }
    }
    break;
  }
  }
}
