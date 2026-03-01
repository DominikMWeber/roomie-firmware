#include <Arduino.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define APP_LOG_TAG "app.main"
#include "logging/app_log.h"
#include "logging/app_base_log.h"
#include "app/fsm/fsm.h"
#include "app/fsm/fsm_actions.h"
#include "app/call_runtime/call_runtime.h"
#include "app/user_feedback/user_feedback.h"
#include "network/broker_comm/broker_comm.h"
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

  /* Initialize application and base (libs/driver) logging modules. */
  app_log_init();      // Application logging
  app_base_log_init(); // Driver / Library logging

  /* Initialize NV Flash memory storage for user credentials. */
  credential_storage_init();

  /* Initialize user input module with buttons. */
  user_input_init();

  /* Initialize user feedback with RGB LED. */
  user_feedback_init();

  /* Initialize audio hardware drivers. */
  call_runtime_init_hardware();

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
  /* Always update user input (buttons, factory reset detection) regardless of system state. */
  user_input_loop_update();

  /* Always update user feedback (RGB LED) regardless of system state. */
  user_feedback_loop_update();

  /* Execute actions according to current system state. */
  fsm_state = fsm_get_state();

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
    conn_manager_loop_update();
    break;
  }

  case FSM_STATE_READY:
  case FSM_STATE_INCOMING:
  case FSM_STATE_DURING_CALL:
  case FSM_STATE_OUTGOING:
  {
    /* Check if WiFi and MQTT are still up, if not notify FSM and change to FSM_STATE_CONNECT. */
    conn_manager_watchdog_loop_update();

    // TODO: +++ Check if system is failsafe after connection loss in this loop
    // (state is not updated here after connection loss and preceeding function calls in this loop might fail!!!)

    /* Publish pending MQTT messages to broker and poll for remote MQTT events. */
    broker_comm_loop_update();

    switch (fsm_state)
    {
    case FSM_STATE_READY:
    {
      /* Wait for a call and play queued one-shot tones. */
      call_runtime_ready_loop_update();
      break;
    }
    case FSM_STATE_INCOMING:
    {
      /* Incoming Call. */
      call_runtime_incoming_loop_update();
      break;
    }
    case FSM_STATE_DURING_CALL:
    {
      /* Stream audio during call. */
      call_runtime_stream_loop_update();
      break;
    }
    case FSM_STATE_OUTGOING:
    {
      /* Outgoing Call .*/
      call_runtime_outgoing_loop_update();
      break;
    }
    }
    break;
  }
  }

  taskYIELD(); // Let the WiFi task do its thing.
}
