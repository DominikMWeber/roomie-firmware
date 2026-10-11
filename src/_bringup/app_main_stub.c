/** @file app_main_stub.c
 *
 * @brief Temporary espidf build-system bring-up stub.
 *
 * @details
 * Isolates "does platform/board/partitions/sdkconfig/linker resolve
 * correctly under framework=espidf" from the real Arduino-removal work in
 * main.cpp/wifi_manager.cpp/audio_stream.cpp, which still depend on Arduino
 * and aren't migrated yet. Also smoke-tests each already-migrated file as it
 * lands (currently: credential_storage.c), since main.cpp's real app_main()
 * -- the normal way to reach them -- doesn't exist until the last step.
 * Delete this directory and src/CMakeLists.txt's reference to it once
 * main.cpp gets its real app_main().
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */
#include "esp_log.h"
#include "nvs_flash.h"

#include "platform/credential_storage/credential_storage.h"

#define TAG "bringup"

static void credential_storage_smoke_test(void)
{
    if (credential_storage_init() != CRED_STORAGE_OK)
    {
        ESP_LOGE(TAG, "credential_storage smoke test: init FAILED");
        return;
    }

    if (credential_storage_save_wifi("bringup-ssid", "bringup-pwd") !=
        CRED_STORAGE_OK)
    {
        ESP_LOGE(TAG, "credential_storage smoke test: save FAILED");
        return;
    }

    if (credential_storage_has_wifi() != CRED_STORAGE_OK)
    {
        ESP_LOGE(TAG, "credential_storage smoke test: has_wifi FAILED");
        return;
    }

    char ssid[32] = {0};
    char pwd[32]  = {0};
    if (credential_storage_load_wifi(ssid, sizeof(ssid), pwd, sizeof(pwd)) !=
        CRED_STORAGE_OK)
    {
        ESP_LOGE(TAG, "credential_storage smoke test: load FAILED");
        return;
    }

    if (credential_storage_clear_wifi() != CRED_STORAGE_OK)
    {
        ESP_LOGE(TAG, "credential_storage smoke test: clear FAILED");
        return;
    }

    if (credential_storage_has_wifi() == CRED_STORAGE_OK)
    {
        ESP_LOGE(TAG,
                 "credential_storage smoke test: has_wifi still OK after "
                 "clear, FAILED");
        return;
    }

    ESP_LOGI(TAG, "credential_storage smoke test PASSED (ssid='%s' pwd='%s')",
             ssid, pwd);
}

void app_main(void)
{
    /* Normally done once in main.cpp's app_main() (Step 5) before anything
     * touches NVS -- done here for now since that doesn't exist yet. */
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES ||
        ret == ESP_ERR_NVS_NEW_VERSION_FOUND)
    {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    ESP_LOGI(TAG, "espidf build-system bring-up OK");

    credential_storage_smoke_test();
}
