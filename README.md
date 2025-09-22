# ESP32 Intercom

## TODOs

- `lib/mic_drv/mic_drv.c:42` Double-check this.
- `lib/btn_drv/btn_drv.c:1` Use FreeRTOS tick interrupt for debouncing when porting to ESP32 IDF
- `lib/rgb_led_drv/rgb_led_drv.cpp:28` use different channels for every driver instance (right?)
- `lib/rgb_led_drv/rgb_led_drv.cpp:63` Only use timer for incoming or outgoing call
- `lib/rgb_led_drv/rgb_led_drv.cpp:150` Check neccessary casts and use 1000.0f instead of 1000.0 (double):
- `src/main.cpp:11` Sketch Peripheral block diagram
- `src/main.cpp:12` Add ressource dependencies to driver modules
- `src/main.cpp:32` 
- `src/main.cpp:75` move this to fsm_actions module (after all other modules are done)
- `src/main.cpp:81` write button driver with debouncing logic
- `src/call/call.cpp:51` Check for relevant error codes in firmware.
- `src/call/call.cpp:63` Check for relevant error codes in firmware.
- `src/call/call.cpp:72` Check for relevant error codes in firmware.
- `src/call/call.cpp:79` Check for error codes with error handling macros
- `src/call/call.cpp:107` Check all if's for proper conditions
- `src/call/call.cpp:146` reset file pointer when leaving this state
- `src/call/call.cpp:157` reset file pointer when leave this state
- `src/call/call.cpp:211` Restart audio playback.
- `src/mqtt/mqtt.cpp:31` move to config file.
- `src/fsm/fsm.h:88` implement all transition functions.
- `src/fsm/fsm_actions.cpp:13` move to this module
- `include/hw_config.h:17` Refactor defines with ..._PIN
- `include/hw_config.h:33` Be aware that the current Arduino code uses the standard VSPI pins for the SD card (see comments below).
