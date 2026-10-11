# Arduino removal (see feature/remove-arduino), in progress: only files
# already migrated off Arduino + the bring-up stub are registered here.
# main.cpp, wifi_manager.cpp and audio_stream.cpp still depend on Arduino and
# aren't migrated yet -- registering them would break this build. Replace
# this file's contents with the full src/ tree once that migration lands.
idf_component_register(
    SRCS
        "version.c"
        "logging/app_log.c"
        "logging/app_base_log.c"
        "platform/credential_storage/credential_storage.c"
        "_bringup/app_main_stub.c"
    INCLUDE_DIRS
        "."
        "logging"
        "platform/credential_storage"
    REQUIRES
        nvs_flash
)
