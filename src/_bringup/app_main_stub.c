/** @file app_main_stub.c
 *
 * @brief Temporary espidf build-system bring-up stub.
 *
 * @details
 * Isolates "does platform/board/partitions/sdkconfig/linker resolve
 * correctly under framework=espidf" from the real Arduino-removal work in
 * main.cpp/wifi_manager.cpp/audio_stream.cpp/credential_storage.cpp, which
 * still depend on Arduino and aren't migrated yet. Delete this directory and
 * src/CMakeLists.txt's reference to it once main.cpp gets its real
 * app_main().
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */
#include "esp_log.h"

#define TAG "bringup"

/* Deliberately does not reference version.c's fw_version_marker -- the
 * point of this stub is to prove -Wl,-u,fw_version_marker (in
 * platformio.ini) still force-retains it despite --gc-sections, the same
 * way production code relies on it (see include/version.h). Check with
 * `strings firmware.bin | grep FW_VERSION`, not by reading this file. */
void app_main(void) { ESP_LOGI(TAG, "espidf build-system bring-up OK"); }
