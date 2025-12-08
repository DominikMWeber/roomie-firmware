# ESP32 Intercom

## TODOs

- `TODOs.txt:1` +++ Assemble both hardware POCs with ESP32 S3
- `TODOs.txt:2` +++ Research for new speakers
- `lib/credential_storage/credential_storage.cpp:12` Improve readability of this module
- `lib/rgb_led_drv/rgb_led_drv.cpp:28` + use different channels for every driver instance (right?)
- `lib/rgb_led_drv/rgb_led_drv.cpp:63` ++ Only use timer for incoming or outgoing call
- `lib/rgb_led_drv/rgb_led_drv.cpp:150` + Check neccessary casts and use 1000.0f instead of 1000.0 (double):
- `src/main.cpp:12` ++ Check driver lib modules for interoperability, refactor them if neccessary
- `src/main.cpp:13` ++ Check drivers for thread safety
- `src/main.cpp:14` + Rebranding from 'Intercom' to 'roomie' (MQTT messages, HA, ...)
- `src/main.cpp:15` + Sketch Peripheral block diagram
- `src/main.cpp:16` + Add ressource dependencies to driver modules
- `src/main.cpp:17` ++ Streamline code: Check for unneccessary includes, check coding guidelines according to BARR2018 etc., check size_t and datatypes.
- `src/main.cpp:118` ++ Check if its better to init all drivers together here rather than in application modules
- `src/main.cpp:147` ++ This function shouldn't block completely, since the issue for not connecting to MQTT server could be Wifi too, see Wifi code above
- `src/call/call.cpp:19` ++ Improve audio quality: Make a diagram of the audio processing chain with latency etc.
- `src/call/call.cpp:20` + Implement adaptive VOX threshold based on ambient noise
- `src/call/call.cpp:65` + Implement proper error handling and recovery
- `src/call/call.cpp:80` + Implement proper error handling and recovery
- `src/call/call.cpp:92` + Implement proper error handling and recovery
- `src/call/call.cpp:102` + Implement proper error handling and recovery
- `src/call/call.cpp:108` + Implement proper error handling and recovery
- `src/call/call.cpp:114` + Implement proper error handling and recovery
- `src/call/call.cpp:120` + Implement proper error handling and recovery
- `src/call/call.cpp:134` + Implement proper error handling and recovery
- `src/call/call.cpp:145` Handle error return
- `src/call/call.cpp:326` Handle error return
- `src/mqtt/mqtt.cpp:15` ++ Refactor MQTT messages to topic + payload -> IP address should be payload, not included in topic!!!
- `src/mqtt/mqtt.cpp:34` +++ move to config file.
- `src/fsm/fsm_actions.cpp:79` (Optional) Play start of call sound here
- `include/credentials.h:4` +++ Provide conventient method for user access here.
- `include/peripheral_config.h:18` +++ Put all ESP32 peripherals (Timer, I2S, GPIOs) here
- `include/peripheral_config.h:35` + Refactor defines with ..._PIN
- `include/peripheral_config.h:49` + Be aware that the current Arduino code uses the standard VSPI pins for the SD card (see comments below).
- `scripts/mqtt_broker/roomie_mqtt_handler.py:57` +++ Handle more than 2 devices, ensure robustness
- `scripts/mqtt_broker/roomie_mqtt_handler.py:171` Put topic at top of file (Optional)
