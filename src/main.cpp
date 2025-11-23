#include <Arduino.h>
#include <WiFi.h>
//
#include "fsm/fsm.h"
#include "fsm/fsm_actions.h"
#include "mqtt/mqtt.h"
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
static bool green_was_pressed = false;
static bool red_was_pressed = false;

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

void poll_system_events()
{
  /* Poll remote events. */
  mqtt_poll_fsm_events();

  /* Poll local button events with edge detection. */
  bool green_current = btn_drv_is_pressed(&green_button);
  bool red_current = btn_drv_is_pressed(&red_button);

  // Green button just pressed
  if (BTN_DRV_PRESSED(green_current, green_was_pressed))
  {
    /* Trigger both possible events (accept and request) since the FSM ignores irrelevant events. */
    fsm_event_t fsm_event_accept = {.sig = HOST_ACCEPT_SIG, .from_local = true};
    fsm_event_t fsm_event_request = {.sig = HOST_REQUEST_SIG, .from_local = true};

    fsm_dispatch(&fsm_event_accept);
    fsm_dispatch(&fsm_event_request);
  }

  // Red button just released (better UX - prevents accidental hang-ups)
  if (BTN_DRV_RELEASED(red_current, red_was_pressed))
  {
    fsm_event_t fsm_event_reject = {.sig = HOST_REJECT_SIG, .from_local = true};
    fsm_dispatch(&fsm_event_reject);
  }

  // Update previous states for edge detection
  green_was_pressed = green_current;
  red_was_pressed = red_current;
}

/* Init function will be called by the FSM at startup */
// TODO: + Move this code to fsm_actions module (after all other modules are complete)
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
  /* Update button debouncing. */
  btn_drv_update_debounce();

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

  // call_loopback_test();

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
}
