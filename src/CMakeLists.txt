# Arduino removal (see feature/remove-arduino), in progress: only files
# already migrated off Arduino + the bring-up stub are registered here.
# main.cpp and audio_stream.cpp still depend on Arduino and aren't migrated
# yet -- registering them would break this build. Replace this file's
# contents with the full src/ tree once that migration lands.
idf_component_register(
    SRCS
        "version.c"
        "logging/app_log.c"
        "logging/app_base_log.c"
        "platform/credential_storage/credential_storage.c"
        "network/wifi_manager/wifi_manager.c"
        "network/captive_portal/captive_portal.cpp"
        "network/coap_comm/coap_comm.c"
        "network/conn_manager/conn_manager.c"
        "network/audio_stream/audio_stream.c"
        "platform/audio_io/audio_io.c"
        "platform/audio_pipeline/audio_frame_fifo.c"
        "platform/audio_pipeline/audio_tick.c"
        "_bringup/app_main_stub.c"
    INCLUDE_DIRS
        "."
        "logging"
        "platform/credential_storage"
        "network/wifi_manager"
        "network/captive_portal"
        "network/coap_comm"
        "network/conn_manager"
        "network/audio_stream"
        "platform/audio_io"
        "platform/audio_pipeline"
    REQUIRES
        nvs_flash
        esp_wifi
        esp_netif
        esp_event
        esp_http_server
        lwip
)
