# ESP32 Intercom

## TODOs

- `lib/credential_storage/credential_storage.cpp:12` Improve readability of this module
- `src/main.cpp:17` ++ Check if nested includes are neccessary, check for best practice
- `src/main.cpp:18` ++ Check driver lib modules for interoperability, refactor them if neccessary
- `src/main.cpp:19` ++ Check drivers for thread safety
- `src/main.cpp:20` + Rebranding from 'Intercom' to 'roomie' (MQTT messages, HA, ...)
- `src/main.cpp:21` + Add ressource dependencies to driver modules
- `src/main.cpp:22` ++ Streamline code: Check for unneccessary includes, check coding guidelines according to BARR2018 etc., check size_t and datatypes.
- `src/main.cpp:109` +++ Check if system is failsafe after connection loss in this loop
- `src/mqtt/mqtt.h:32` Update docstring
- `src/mqtt/mqtt.cpp:10` WiFi should not appear here
- `src/mqtt/mqtt.cpp:18` ++ Refactor MQTT messages to topic + payload -> IP address should be payload, not included in topic!!!
- `src/mqtt/mqtt.cpp:37` +++ move to config file.
- `src/mqtt/mqtt.cpp:64` WiFi should not appear here
- `src/mqtt/mqtt.cpp:82` Check error codes
- `src/fsm/fsm_actions.cpp:119` (Optional) Play start of call sound here
- `src/fsm/fsm.c:328` Maybe do someting here, I have to think about what to do...
- `src/audio_io/audio_io.cpp:95` Check non-existent error code
- `src/call_session/call_session.cpp:47` + Implement proper error handling and recovery
- `src/call_session/call_session.cpp:53` + Implement proper error handling and recovery
- `src/call_session/call_session.cpp:72` + Implement proper error handling and recovery
- `src/call_session/call_session.cpp:86` + Implement proper error handling and recovery
- `include/credentials.h:4` +++ Provide conventient method for user access here.
- `scripts/mqtt_broker/roomie_mqtt_handler.py:57` +++ Handle more than 2 devices, ensure robustness
- `scripts/mqtt_broker/roomie_mqtt_handler.py:171` Put topic at top of file (Optional)
