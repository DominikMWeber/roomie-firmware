/* Claude Code verdict: solid FSM + layering, main gaps are stubbed error
 * propagation and no RT guarantee for audio. */
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <Arduino.h>

#define APP_LOG_TAG "app.main"
#include "app/call_runtime/call_runtime.h"
#include "app/fsm/fsm.h"
#include "app/fsm/fsm_actions.h"
#include "app/user_feedback/user_feedback.h"
#include "error_handling/error_handling.h"
#include "logging/app_base_log.h"
#include "logging/app_log.h"
#include "network/coap_comm/coap_comm.h"
#include "network/conn_manager/conn_manager.h"
#include "platform/credential_storage/credential_storage.h"
#include "platform/fw_update/fw_update.h"
#include "platform/user_input/user_input.h"
#include "version.h"

/* FSM */
static fsm_state_id_t fsm_state;

void setup() // Called by Arduino framework
{
    /* Initialize FSM and its callbacks. */
    fsm_actions_register_actions(); // Register FSM callbacks.
    fsm_init();                     // Initialize system and kick off FSM.
}

/**
 * @brief Minimal init before FSM_STATE_FW_UPDATE can run: Serial + logging
 *        only. Everything else is deferred to system_init_late(), so a
 *        broken peripheral there can never block an SD-card update check.
 */
extern "C" void system_init_early()
{
    Serial.begin(115200);
    delay(100);

    /* Initialize application and base (libs/driver) logging modules. */
    app_log_init();
    app_base_log_init();

    /* First of all, log firmware version (if nothing else works). */
    APP_LOGI("Firmware version: %s", FW_VERSION_STRING);
}

/**
 * @brief Rest of system init, run after the firmware-update check concludes
 *        (from fsm_handle_fw_update_to_connect() in fsm_actions.c).
 */
extern "C" void system_init_late()
{
    app_error_t init_error = APP_ERROR_NONE;

    /* Initialize user feedback with RGB LED. */
    if (user_feedback_init() != USER_FEEDBACK_OK)
    {
        init_error = APP_ERROR_USER_FEEDBACK_INIT;
    }

    /* Initialize user input module with buttons. */
    if (init_error == APP_ERROR_NONE)
    {
        if (user_input_init() != USER_INPUT_OK)
        {
            init_error = APP_ERROR_USER_INPUT_INIT;
        }
    }

    /* Initialize NV Flash memory storage for user credentials. */
    if (init_error == APP_ERROR_NONE)
    {
        if (credential_storage_init() != CRED_STORAGE_OK)
        {
            init_error = APP_ERROR_CREDENTIAL_STORAGE_INIT;
        }
    }

    /* Initialize audio hardware drivers. */
    if (init_error == APP_ERROR_NONE)
    {
        if (call_runtime_init_hardware() != CALL_RUNTIME_OK)
        {
            init_error = APP_ERROR_CALL_RUNTIME_INIT;
        }
    }

    /* Initialize connection manager, which will handle connects and reconnects.
     */
    if (init_error == APP_ERROR_NONE)
    {
        if (conn_manager_init() != CONN_MANAGER_OK)
        {
            init_error = APP_ERROR_CONN_MANAGER_INIT;
        }
    }

    if (init_error != APP_ERROR_NONE)
    {
        APP_LOGE("System init failed (%s / code=%d)",
                 app_error_to_str(init_error), init_error);

        app_set_last_error(init_error, NULL);
        fsm_event_t evt = {.sig = NON_RECOVERABLE_SIG, .from_local = true};
        fsm_dispatch(&evt);

        return;
    }

    /* NOTE: The network will be ramped-up in FSM_STATE_CONNECT state. */
    APP_LOGI("System initialized");
}

/**
 * @brief Reset the system. Called by the FSM after manual user reset.
 */
extern "C" void system_factory_reset()
{
    credential_storage_clear_wifi();
    fw_update_clear_history();

    delay(1000);
    APP_LOGI("Factory Reset triggered: Restarting device...");
    delay(500);

    ESP.restart();
}

/**
 * @brief Main system loop. Called by Arduino framework repeatedly.
 */
void loop()
{
    /* Execute actions according to current system state. */
    fsm_state = fsm_get_state();

    /* Update user input in all states. */
    user_input_loop_update();

    /* Udate user feedback (RGB LED) in all states. */
    user_feedback_loop_update();

    switch (fsm_state)
    {
    case FSM_STATE_INIT:
    {
        // Nothing to do - FSM handles init
        break;
    }

    case FSM_STATE_FW_UPDATE:
    {
        /* Drives the chunked flash-write loop if an update is in progress.
         * No-ops immediately if fw_update_check_and_apply() already
         * resolved synchronously (the common no-update-available case).
         * fw_update itself knows nothing about the FSM, so this dispatches
         * on its behalf when it reports the update phase concluded. */
        if (fw_update_loop_update() == FW_UPDATE_RESULT_DONE)
        {
            fsm_event_t evt = {.sig = FW_UPDATE_DONE_SIG, .from_local = true};
            fsm_dispatch(&evt);
        }
        break;
    }

    case FSM_STATE_CONNECT:
    {
        /* Establish all network services (Credential Webportal, WiFi, CoAP). */
        conn_manager_loop_update();
        // TODO: Implement app error handling
        // TODO: Connect functions are blocking, this potentially causes the
        // system to be unresponsive for a while during connection attempts.
        // Consider refactoring connection manager to be non-blocking.
        break;
    }

    case FSM_STATE_READY:
    case FSM_STATE_INCOMING:
    case FSM_STATE_DURING_CALL:
    case FSM_STATE_OUTGOING:
    case FSM_STATE_NOTIFY:
    {
        /* Check if WiFi and CoAP are still up, if not notify FSM and change to
         * FSM_STATE_CONNECT. */
        conn_manager_watchdog_loop_update(); // TODO: Implement app error
                                             // handling

        // TODO: +++ Check if system is failsafe after connection loss in this
        // loop (state is not updated here after connection loss and preceeding
        // function calls in this loop might fail!!!)

        /* Poll for incoming CoAP messages and dispatch pending events. */
        coap_comm_loop_update();

        /* Supervise timeout for outgoing calls */
        fsm_actions_loop_update();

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
        case FSM_STATE_NOTIFY:
        {
            /* Notify state completion is supervised in fsm_actions_loop_update.
             */
            break;
        }
        }
        break;
    }
    }

    taskYIELD(); // yield CPU to WiFi stack
}
