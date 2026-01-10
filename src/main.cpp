#include <Arduino.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define APP_LOG_TAG "app.main"
#include "logging/app_log.h"
#include "logging/app_base_log.h"
#include "app/fsm/fsm.h"
#include "app/fsm/fsm_actions.h"
#include "app/call_session/call_session.h"
#include "network/mqtt/mqtt.h"
#include "network/conn_manager/conn_manager.h"
#include "platform/user_input/user_input.h"
#include "platform/credential_storage/credential_storage.h"

// TODO: ++ Check if nested includes are neccessary, check for best practice
// TODO: ++ Check driver lib modules for interoperability, refactor them if neccessary
// TODO: ++ Check drivers for thread safety
// TODO: + Rebranding from 'Intercom' to 'roomie' (MQTT messages, HA, ...)
// TODO: + Add ressource dependencies to driver modules
// TODO: ++ Streamline code: Check for unneccessary includes, check coding guidelines according to BARR2018 etc., check size_t and datatypes.
// TODO: ++ Split firmware into Driver/Platform/Application code

/* FSM */
static fsm_state_id_t fsm_state;

void setup() // Called by Arduino framework
{
  /* Initialize FSM and its callbacks. */
  fsm_actions_register_actions(); // Register FSM callbacks.
  fsm_init();                     // Initialize system and kick off FSM.
}

void system_init()
{
  Serial.begin(115200);
  delay(100);

  /* Initialize application and base (libs/driver) logging modules.
     NOTE: I use two separate implementations because the base modules use a callback structure for logging,
     while the app modules include the log modules directly. */
  app_log_init();
  app_base_log_init();

  /* Initialize NV Flash memory storage for user credentials. */
  credential_storage_init();

  /* Initialize user input module with buttons. */
  user_input_init();

  /* Initialize audio hardware drivers. */
  call_session_init_hardware();

  /* Initialize connection manager, which will handle connects and reconnects. */
  conn_manager_init();

  /* NOTE: The network itself will be ramped-up in FSM_STATE_CONNECT state, not here. */
  APP_LOGI("System initialized");
}

/**
 * @brief Reset the system. Called by the FSM after manual user reset.
 */
void system_factory_reset()
{
  credential_storage_clear_wifi();

  delay(1000);
  APP_LOGI("Restarting device");
  delay(500);

  ESP.restart();
}

/**
 * @brief Main system loop. Called by Arduino framework repeatedly.
 */
void loop()
{
  /* Execute actions according to current state. */
  fsm_state = fsm_get_state();

  /* Update user input (buttons, factory reset detection). */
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
    /* Establish all network services (Credential Webportal, WiFi, MQTT). */
    call_session_connect_loop();
    break;
  }

  case FSM_STATE_READY:
  case FSM_STATE_INCOMING:
  case FSM_STATE_DURING_CALL:
  case FSM_STATE_OUTGOING:
  {
    /* Check if WiFi and MQTT are still up, if not notify FSM and change to FSM_STATE_CONNECT. */
    conn_manager_watchdog();

    // TODO: +++ Check if system is failsafe after connection loss in this loop
    // (state is not updated here after connection loss and preceeding function calls in this loop might fail!!!)

    /* Publish pending MQTT messages to broker and poll for remote MQTT events. */
    mqtt_dispatch();
    mqtt_poll_fsm_events();

    switch (fsm_state)
    {
    case FSM_STATE_READY:
    {
      /* Wait for a call. */
      break;
    }
    case FSM_STATE_INCOMING:
    {
      /* Incoming Call. */
      call_session_incoming_loop();
      break;
    }
    case FSM_STATE_DURING_CALL:
    {
      /* Stream audio during call. */
      call_session_loop();
      break;
    }
    case FSM_STATE_OUTGOING:
    {
      /* Outgoing Call .*/
      call_session_outgoing_loop();
      break;
    }
    }
    break;
  }
  }

  taskYIELD(); // Let the WiFi task do its thing.
}
