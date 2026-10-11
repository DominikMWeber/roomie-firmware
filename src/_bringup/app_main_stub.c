/** @file app_main_stub.c
 *
 * @brief Temporary espidf build-system / Arduino-removal bring-up stub.
 *
 * @details
 * Isolates "does platform/board/partitions/sdkconfig/linker resolve
 * correctly under framework=espidf" and "do the already-migrated files work"
 * from the real Arduino removal still pending in main.cpp/audio_stream.cpp,
 * which still depend on Arduino and aren't migrated yet. Drives the real
 * conn_manager state machine (provisioning -> WiFi -> module init) so
 * wifi_manager.c/captive_portal.cpp/conn_manager.c/coap_comm.c get exercised
 * for real on hardware, not just compiled. Delete this directory and
 * src/CMakeLists.txt's reference to it once main.cpp gets its real
 * app_main().
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"

#include "network/conn_manager/conn_manager.h"
#include "network/wifi_manager/wifi_manager.h"
#include "platform/credential_storage/credential_storage.h"

#define TAG "bringup"

static void on_connected(void) { ESP_LOGI(TAG, "conn_manager: on_connected"); }

static void on_disconnected(void)
{
    ESP_LOGW(TAG, "conn_manager: on_disconnected");
}

static void on_init_call_runtime(void)
{
    ESP_LOGI(TAG, "conn_manager: on_init_call_runtime (no-op, call_runtime "
                  "isn't wired up in this bring-up stub)");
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

    credential_storage_init();

    static const conn_manager_callbacks_t callbacks = {
        .on_connected          = on_connected,
        .on_disconnected       = on_disconnected,
        .on_init_call_runtime  = on_init_call_runtime,
    };
    conn_manager_register_callbacks(&callbacks);
    conn_manager_init();

    ESP_LOGI(TAG, "conn_manager started -- watch for either the captive "
                  "portal AP (roomie.setup.XXXXXX) or a stored-credential "
                  "reconnect");

    bool ready_logged = false;
    for (;;)
    {
        conn_manager_loop_update();
        conn_manager_wifi_watchdog_loop_update();

        if (wifi_is_connected() == true && ready_logged == false)
        {
            ESP_LOGI(TAG, "bring-up: WiFi connected, local IP=0x%08x",
                     (unsigned int)wifi_get_local_ip());
            ready_logged = true;
        }

        vTaskDelay(pdMS_TO_TICKS(16));
    }
}
