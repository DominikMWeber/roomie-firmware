# ESP32 Intercom

## TODOs

- `TODOs.txt:1` +++ Assemble both hardware POCs with ESP32 S3
- `TODOs.txt:2` +++ Research for new speakers
- `lib/credential_storage/credential_storage.cpp:12` Improve readability of this module
- `lib/btn_drv/btn_drv.c:1` Use FreeRTOS tick interrupt for debouncing when porting to ESP32 IDF
- `lib/btn_drv/btn_drv.c:9` Implement static array for all buttons to keep track of button count. Initialize timer on first button. Deinitalize timer on last button's deinit.
- `lib/btn_drv/btn_drv.c:21` Use button device struct variables here.
- `lib/btn_drv/btn_drv.c:25` Debounce 6 times for 60 ms.
- `lib/btn_drv/btn_drv.h:30` Add timer instance define here.
- `lib/mic_drv_i2s/mic_drv_i2s.c:42` Double-check this.
- `lib/rgb_led_drv/rgb_led_drv.cpp:28` + use different channels for every driver instance (right?)
- `lib/rgb_led_drv/rgb_led_drv.cpp:63` ++ Only use timer for incoming or outgoing call
- `lib/rgb_led_drv/rgb_led_drv.cpp:150` + Check neccessary casts and use 1000.0f instead of 1000.0 (double):
- `lib/spk_drv/spk_drv.c:16` +++ Implement gain adjustment of speaker (connect to HW potentiometer if possible)
- `lib/spk_drv/spk_drv.c:40` + Make configurable (left, right, stereo) --- TODO: +++ Make configurable (left, right, stereo)
- `src/main.cpp:11` ++ Check driver lib modules for interoperability, refactor them if neccessary
- `src/main.cpp:12` + Rebranding from 'Intercom' to 'roomie' (MQTT messages, HA, ...)
- `src/main.cpp:13` + Sketch Peripheral block diagram
- `src/main.cpp:14` + Add ressource dependencies to driver modules
- `src/main.cpp:15` + Streamline code: Check for unneccessary includes, check coding guidelines according to BARR2018 etc., check size_t and datatypes.
- `src/main.cpp:100` + Move this code to fsm_actions module (after all other modules are complete)
- `src/main.cpp:106` ++ write button driver with debouncing logic
- `src/main.cpp:113` ++ Check if its better to init all drivers together here rather than in application modules
- `src/main.cpp:139` ++ This function shouldn't block completely, since the issue for not connecting to MQTT server could be Wifi too, see Wifi code above
- `src/call/call.cpp:16` +++ Add Automatic Voice Switch (VOX)
- `src/call/call.cpp:52` + Check for relevant error codes in firmware.
- `src/call/call.cpp:63` + Check for relevant error codes in firmware.
- `src/call/call.cpp:72` + Check for relevant error codes in firmware.
- `src/call/call.cpp:79` + Check for error codes with error handling macros
- `src/mqtt/mqtt.cpp:14` ++ Refactor MQTT messages to topic + payload -> IP address should be payload, not included in topic!!!
- `src/mqtt/mqtt.cpp:33` +++ move to config file.
- `src/fsm/fsm_actions.cpp:13` + move to this module
- `include/credentials.h:4` +++ Provide conventient method for user access here.
- `include/peripheral_config.h:21` +++ Put all ESP32 peripherals (Timer, I2S, GPIOs) here
- `include/peripheral_config.h:26` + Refactor defines with ..._PIN
- `include/peripheral_config.h:47` + Be aware that the current Arduino code uses the standard VSPI pins for the SD card (see comments below).
- `scripts/mqtt_broker/mqtt_intercom_handler.py:24` +++ Handle more than 2 devices, ensure robustness
