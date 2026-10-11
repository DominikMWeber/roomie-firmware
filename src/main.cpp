/* Claude Code verdict: solid FSM + layering, main gaps are stubbed error
 * propagation and no RT guarantee for audio. */
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_system.h"
#include "nvs_flash.h"

#define APP_LOG_TAG "app.main"
#include "app/call_runtime/call_runtime.h"
#include "app/fsm/fsm.h"
#include "app/fsm/fsm_actions.h"
#include "app/user_feedback/user_feedback.h"
#include "error_handling/error_handling.h"
#include "logging/app_base_log.h"
#include "logging/app_log.h"
#include "logging/timing_debug.h"
#include "network/coap_comm/coap_comm.h"
#include "network/conn_manager/conn_manager.h"
#include "platform/credential_storage/credential_storage.h"
#include "platform/fw_update/fw_update.h"
#include "platform/user_input/user_input.h"
#include "version.h"

/* FSM */
static fsm_state_id_t fsm_state;

/* Bring-up instrumentation: loop() duration during a call, split into
 * DMA-wait vs. work time, see timing_debug.h. */
#define APP_LOOP_TIMING_LOG_INTERVAL_CALLS 100 // ~1.6s @ 16ms/frame
static timing_stat_t app_loop_timing      = TIMING_STAT_INIT;
static timing_stat_t app_loop_dma_timing  = TIMING_STAT_INIT;
static timing_stat_t app_loop_work_timing = TIMING_STAT_INIT;

/**
 * @brief Samples loop()'s total/DMA-wait/work time for this pass and logs a
 * min/avg/max summary every APP_LOOP_TIMING_LOG_INTERVAL_CALLS calls.
 */
static void _app_loop_timing_record(int64_t loop_start_us, int64_t loop_dma_us)
{
    const int64_t loop_us = timing_now_us() - loop_start_us;
    const int64_t work_us = loop_us - loop_dma_us;

    timing_stat_sample(&app_loop_timing, loop_us);
    timing_stat_sample(&app_loop_dma_timing, loop_dma_us);
    timing_stat_sample(&app_loop_work_timing, work_us);

    if (!timing_stat_due(&app_loop_timing, APP_LOOP_TIMING_LOG_INTERVAL_CALLS))
    {
        return;
    }

    APP_LOGD("loop() timing during call over %lu passes: "
             "total(min=%lldus avg=%lldus max=%lldus) "
             "dma-wait(min=%lldus avg=%lldus max=%lldus) "
             "work(min=%lldus avg=%lldus max=%lldus)",
             (unsigned long)app_loop_timing.count,
             (long long)app_loop_timing.min_us,
             (long long)(app_loop_timing.sum_us / app_loop_timing.count),
             (long long)app_loop_timing.max_us,
             (long long)app_loop_dma_timing.min_us,
             (long long)(app_loop_dma_timing.sum_us / app_loop_timing.count),
             (long long)app_loop_dma_timing.max_us,
             (long long)app_loop_work_timing.min_us,
             (long long)(app_loop_work_timing.sum_us / app_loop_timing.count),
             (long long)app_loop_work_timing.max_us);

    timing_stat_reset(&app_loop_timing);
    timing_stat_reset(&app_loop_dma_timing);
    timing_stat_reset(&app_loop_work_timing);
}

/**
 * @brief Early boot: NVS + logging only, so a broken peripheral in
 *        system_init() can never block an SD-card update check. Called from
 *        FSM_STATE_BOOT's entry action.
 */
extern "C" void system_boot()
{
    /* Must run before anything touches NVS (credential_storage, fw_update,
     * wifi_manager) -- Arduino used to do this implicitly during its own
     * startup. Console output itself needs no init call here: it's a pure
     * sdkconfig matter (CONFIG_ESP_CONSOLE_UART_DEFAULT) now, already active
     * before app_main() runs. */
    esp_err_t nvs_err = nvs_flash_init();
    if (nvs_err == ESP_ERR_NVS_NO_FREE_PAGES ||
        nvs_err == ESP_ERR_NVS_NEW_VERSION_FOUND)
    {
        ESP_ERROR_CHECK(nvs_flash_erase());
        nvs_err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(nvs_err);

    /* Initialize application and base (libs/driver) logging modules. */
    app_log_init();
    app_base_log_init();

    /* First of all, log firmware version (if nothing else works). */
    APP_LOGI("Firmware version: %s", FW_VERSION_STRING);
}

/**
 * @brief Main system init (LED, buttons, credential storage, audio/SD,
 *        network) - run after the firmware-update check concludes, from
 *        FSM_STATE_INIT's entry action (fsm_handle_init_entry() in
 *        fsm_actions.c).
 */
extern "C" void system_init()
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
        conn_manager_init(); // cannot fail, no return code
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

    vTaskDelay(pdMS_TO_TICKS(1000));
    APP_LOGI("Factory Reset triggered: Restarting device...");
    vTaskDelay(pdMS_TO_TICKS(500));

    esp_restart();
}

/**
 * @brief Main system loop, one pass. Called repeatedly from app_main()'s
 *        forever loop (was Arduino's loop(), called by its hidden loop task).
 */
static void app_loop(void)
{
    const int64_t loop_start_us = timing_now_us();
    int64_t       loop_dma_us   = 0; // set below, only during FSM_STATE_DURING_CALL

    /* Execute actions according to current system state. */
    fsm_state = fsm_get_state();

    /* Update user input in all states. */
    user_input_loop_update();

    /* Udate user feedback (RGB LED) in all states. */
    user_feedback_loop_update();

    switch (fsm_state)
    {
    case FSM_STATE_BOOT:
    {
        // Nothing to do - FSM handles boot
        break;
    }

    case FSM_STATE_FW_UPDATE:
    {
        /* Drives the chunked flash-write loop. fw_update knows nothing
         * about the FSM, so this dispatches on its behalf when done. */
        if (fw_update_loop_update() == FW_UPDATE_RESULT_DONE)
        {
            fsm_event_t evt = {.sig = FW_UPDATE_DONE_SIG, .from_local = true};
            fsm_dispatch(&evt);
        }
        break;
    }

    case FSM_STATE_INIT:
    {
        // Nothing to do here - work happens synchronously in the entry action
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
        /* Check if WiFi is still up, if not notify FSM and change to
         * FSM_STATE_CONNECT. */
        conn_manager_wifi_watchdog_loop_update();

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
            loop_dma_us = call_runtime_get_last_stream_dma_us();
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
        default:
            // Unreachable: the outer switch's case label above only enters
            // here for READY/INCOMING/DURING_CALL/OUTGOING/NOTIFY.
            break;
        }
        break;
    }

    default:
        // FSM_STATE_NON_RECOVERABLE and any future state: nothing to do here.
        break;
    }

    if (fsm_state == FSM_STATE_DURING_CALL)
    {
        _app_loop_timing_record(loop_start_us, loop_dma_us);
    }

    taskYIELD(); // yield CPU to WiFi stack
}

/**
 * @brief Entry point (was Arduino's setup()+loop(): setup() ran once via the
 *        Arduino core's own app_main(), loop() ran forever via its hidden
 *        loop task; both now live directly in this app_main(), ESP-IDF's
 *        real entry point).
 */
extern "C" void app_main(void)
{
    /* Initialize FSM and its callbacks. */
    fsm_actions_register_actions(); // Register FSM callbacks.
    fsm_init();                     // Initialize system and kick off FSM.

    for (;;)
    {
        app_loop();
    }
}
