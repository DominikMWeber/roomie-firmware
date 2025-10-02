# ESP32 Intercom

## TODOs

- `TODOs.txt:1` - TODO: Assemble both hardware POCs
- `TODOs.txt:2` - TODO: Research for new speakers
- `lib/mic_drv/mic_drv.c:42` Double-check this.
- `lib/btn_drv/btn_drv.c:1` Use FreeRTOS tick interrupt for debouncing when porting to ESP32 IDF
- `lib/rgb_led_drv/rgb_led_drv.cpp:28` use different channels for every driver instance (right?)
- `lib/rgb_led_drv/rgb_led_drv.cpp:63` Only use timer for incoming or outgoing call
- `lib/rgb_led_drv/rgb_led_drv.cpp:150` Check neccessary casts and use 1000.0f instead of 1000.0 (double):
- `lib/spk_drv/spk_drv.c:16` Implement gain adjustment of speaker (connect to HW potentiometer if possible)
- `src/main.cpp:11` Rebranding from 'Intercom' to 'roomie' (MQTT messages, HA, ...)
- `src/main.cpp:12` Sketch Peripheral block diagram
- `src/main.cpp:13` Add ressource dependencies to driver modules
- `src/main.cpp:35` Implement wifi reconnect
- `src/main.cpp:78` Move this code to fsm_actions module (after all other modules are complete)
- `src/main.cpp:84` write button driver with debouncing logic
- `src/main.cpp:110` is returning neccessary here? ...after wifi_reconnect() the connection should be established, right?
- `src/call/call.cpp:51` Check for relevant error codes in firmware.
- `src/call/call.cpp:63` Check for relevant error codes in firmware.
- `src/call/call.cpp:72` Check for relevant error codes in firmware.
- `src/call/call.cpp:79` Check for error codes with error handling macros
- `src/call/call.cpp:107` Check all if's for proper conditions
- `src/call/call.cpp:146` reset file pointer when leaving this state
- `src/call/call.cpp:157` reset file pointer when leaving this state, so that the audio plays from the beginning again next time
- `src/call/call.cpp:211` Restart audio playback.
- `src/mqtt/mqtt.cpp:14` Refactor MQTT messages to topic + payload -> IP address should be payload, not included in topic!!!
- `src/mqtt/mqtt.cpp:33` move to config file.
- `src/fsm/fsm.h:88` implement all transition functions.
- `src/fsm/fsm_actions.cpp:13` move to this module
- `include/hw_config.h:17` Refactor defines with ..._PIN
- `include/hw_config.h:33` Be aware that the current Arduino code uses the standard VSPI pins for the SD card (see comments below).
- `scripts/mqtt_broker/mqtt_intercom_handler.py:24` Handle more than 2 devices, ensure robustness
