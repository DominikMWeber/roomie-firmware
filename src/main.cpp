#include <Arduino.h>
#include <WiFi.h>
//
#include "main.h"
#include "fsm/fsm.h"
#include "fsm/fsm_actions.h"
#include "conn_manager/conn_manager.h"
#include "mqtt/mqtt.h"
#include "peripheral_config.h"
#include "call/call.h"
#include "user_input/user_input.h"
#include "../lib/credential_storage/credential_storage.h"

// TODO: ++ Check driver lib modules for interoperability, refactor them if neccessary
// TODO: ++ Check drivers for thread safety
// TODO: + Rebranding from 'Intercom' to 'roomie' (MQTT messages, HA, ...)
// TODO: + Sketch Peripheral block diagram
// TODO: + Add ressource dependencies to driver modules
// TODO: ++ Streamline code: Check for unneccessary includes, check coding guidelines according to BARR2018 etc., check size_t and datatypes.

/* FSM */
static fsm_state_id_t fsm_state;

void setup()
{
  /* Initialize FSM and its callbacks */
  fsm_actions_register_actions(); // Register FSM callbacks.
  fsm_init();                     // After all callbacks have been registered, initialize FSM.

  /* Initialize connection manager */
  conn_manager_init();
}

/* NOTE: Init function will be called by the FSM at system startup. */
void fsm_handle_init()
{
  Serial.begin(115200);
  delay(100);

  /* Initialize credential storage */
  credential_storage_init();

  /* Initialize button configuration */
  btn_drv_config_t green_cfg = {
      .gpio_pin = BTN_GREEN,
      .active_low = true,
      .pull_mode = BTN_DRV_INPUT_PULLUP};

  btn_drv_config_t red_cfg = {
      .gpio_pin = BTN_RED,
      .active_low = true,
      .pull_mode = BTN_DRV_INPUT_PULLUP};

  /* Initialize user input module */
  user_input_init(&green_cfg, &red_cfg);

  /* Initialize audio hardware drivers */
  call_init_hardware();

  Serial.println("Hardware initialized.");
}

void loop()
{
  /* Execute actions according to current state. */
  fsm_state = fsm_get_state();

  /* Update user input (buttons, factory reset detection) */
  user_input_update();

  switch (fsm_state)
  {
  case FSM_STATE_INIT:
  {
    // Nothing to do - FSM handles init
    break;
  }

  case FSM_STATE_CONNECT:
  {
    /* Execute connection state machine */
    conn_manager_loop();
    break;
  }

  case FSM_STATE_READY:
  case FSM_STATE_INCOMING:
  case FSM_STATE_DURING_CALL:
  case FSM_STATE_OUTGOING:
  {
    /* Check if WiFi and MQTT are still up - only when we expect them to be. */
    conn_manager_watchdog();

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
