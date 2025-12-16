/** @file user_input.cpp
 *
 * @brief Implementation of user input handling module.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */
#include "user_input.h"
#include "peripheral_config.h"
#include "../fsm/fsm.h"
#include "../mqtt/mqtt.h"
#include "../../lib/credential_storage/credential_storage.h"
#include <Arduino.h>

// TODO: ++ Refactor this module so that it uses callback functions instead of calling the other modules

/* ###### Private defines ###### */
#define FACTORY_RESET_HOLD_TIME_MS 5000

/* ###### Private variables ###### */
static btn_drv_t green_button;
static const btn_drv_config_t green_cfg = {
    .gpio_pin = BTN_GREEN,
    .active_low = true,
    .pull_mode = BTN_DRV_INPUT_PULLUP};

static btn_drv_t red_button;
static const btn_drv_config_t red_cfg = {
    .gpio_pin = BTN_RED,
    .active_low = true,
    .pull_mode = BTN_DRV_INPUT_PULLUP};

static unsigned long red_button_press_start = 0;
static bool factory_reset_triggered = false;

/* ###### Private functions ###### */

/**
 * @brief Handle factory reset (clear WiFi credentials and restart device)
 */
static void handle_factory_reset()
{
    Serial.println("\n[USER_INPUT] ====================================");
    Serial.println("[USER_INPUT] FACTORY RESET TRIGGERED!");
    Serial.println("[USER_INPUT] Clearing WiFi credentials...");
    Serial.println("[USER_INPUT] ====================================\n");

    credential_storage_clear_wifi();

    delay(1000);
    Serial.println("[USER_INPUT] Restarting device...");
    delay(500);

    ESP.restart();
}

/* ###### Public functions ###### */

int user_input_init()
{
    // Initialize button drivers
    if (btn_drv_open(&green_button, &green_cfg) != BTN_DRV_OK)
    {
        Serial.println("[USER_INPUT] Failed to initialize green button");
        return USER_INPUT_ERROR;
    }

    if (btn_drv_open(&red_button, &red_cfg) != BTN_DRV_OK)
    {
        Serial.println("[USER_INPUT] Failed to initialize red button");
        return USER_INPUT_ERROR;
    }

    red_button_press_start = 0;
    factory_reset_triggered = false;

    Serial.println("[USER_INPUT] Initialized");
    return USER_INPUT_OK;
}

void user_input_update()
{
    // Update button debouncing
    btn_drv_update_debounce();

    // Get current FSM state
    fsm_state_id_t fsm_state = fsm_get_state();

    // Read button edges
    btn_drv_edge_t green_edges = btn_drv_get_edges(&green_button);
    btn_drv_edge_t red_edges = btn_drv_get_edges(&red_button);

    /* ===== GREEN BUTTON LOGIC ===== */
    if (green_edges.pressed_edge)
    {
        fsm_event_t acc = {.sig = HOST_ACCEPT_SIG, .from_local = true};
        fsm_dispatch(&acc);

        fsm_event_t req = {.sig = HOST_REQUEST_SIG, .from_local = true};
        fsm_dispatch(&req);
    }

    /* ===== RED BUTTON LOGIC ===== */
    if (red_edges.pressed_edge)
    {
        // Start tracking hold time
        red_button_press_start = millis();
        factory_reset_triggered = false;
    }

    if (red_edges.released_edge)
    {
        fsm_event_t rej = {.sig = HOST_REJECT_SIG, .from_local = true};
        fsm_dispatch(&rej);

        // Reset hold tracking
        red_button_press_start = 0;
        factory_reset_triggered = false;
    }

    // Check for factory reset (5s hold in READY state)
    if (FSM_STATE_READY == fsm_state && 0 < red_button_press_start && false == factory_reset_triggered)
    {
        unsigned long hold_duration = millis() - red_button_press_start;

        if (FACTORY_RESET_HOLD_TIME_MS <= hold_duration)
        {
            factory_reset_triggered = true;
            handle_factory_reset();
        }
    }

    /* ===== PUSH-TO-TALK LOGIC (during call) ===== */
    if (FSM_STATE_DURING_CALL == fsm_state)
    {
        if (green_edges.pressed_edge)
        {
            mqtt_publish_request_sender_role();
        }
        if (green_edges.released_edge)
        {
            mqtt_publish_release_sender_role();
        }
        mqtt_dispatch();
    }
}
