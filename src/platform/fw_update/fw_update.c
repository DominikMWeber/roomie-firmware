/** @file fw_update.c
 *
 * @brief SD-card firmware updater.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2026 Dominik Weber. All rights reserved.
 */

#include "fw_update.h"

#define APP_LOG_TAG "platform.fw.update"
#include "logging/app_base_log.h"
#include "logging/app_log.h"

#include "version.h"

#include "esp_ota_ops.h"
#include "esp_system.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "peripheral_config.h"
#include "sd_drv/sd_drv.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

/* ###### Private defines ###### */
#define FW_UPDATE_MOUNT_POINT             SD_DRV_MOUNT_POINT
#define FW_UPDATE_CANDIDATE_RELATIVE_PATH "/firmware.bin"
#define FW_UPDATE_CANDIDATE_PATH                                               \
    FW_UPDATE_MOUNT_POINT FW_UPDATE_CANDIDATE_RELATIVE_PATH
#define FW_UPDATE_CHUNK_SIZE      4096U
#define FW_UPDATE_MIN_IMAGE_SIZE  (64U * 1024U)
#define FW_UPDATE_MAX_VERSION_LEN 32U

#define FW_UPDATE_NVS_NAMESPACE    "fwupdate"
#define FW_UPDATE_NVS_KEY_LAST_TRY "last_try"
#define FW_UPDATE_NVS_KEY_TRY_OK   "try_ok"

/* ###### Private variables ###### */
static FILE*                  candidate_file    = NULL;
static const esp_partition_t* target_partition  = NULL;
static esp_ota_handle_t       ota_handle        = 0;
static size_t                 candidate_size    = 0;
static size_t                 bytes_written     = 0;
static bool                   flash_in_progress = false;

/* ###### Private functions ###### */

/**
 * @brief   Abort any in-progress flash attempt and reset internal state so
 *          boot can continue on the current firmware. Caller is responsible
 *          for reporting FW_UPDATE_RESULT_DONE to the application layer.
 */
static void fw_update_abort_and_finish(const char* reason)
{
    if (ota_handle != 0)
    {
        esp_ota_abort(ota_handle);
        ota_handle = 0;
    }

    if (candidate_file != NULL)
    {
        sd_drv_close_file(candidate_file);
        candidate_file = NULL;
    }

    flash_in_progress = false;

    APP_LOGE("Firmware update aborted: %s", reason);
}

/**
 * @brief   Parse a strict `vMAJOR.MINOR.PATCH` string (full match only).
 *
 * Rejects anything with trailing characters (e.g. `-N-gHASH` or `-dirty`
 * suffixes) - only an exact clean release tag is considered a valid,
 * comparable version.
 */
static bool fw_update_parse_clean_version(const char* version_str, int* major,
                                          int* minor, int* patch)
{
    char trailing;
    int  matched =
        sscanf(version_str, "v%d.%d.%d%c", major, minor, patch, &trailing);

    return (matched == 3);
}

/**
 * @brief   Compare two MAJOR.MINOR.PATCH tuples, strcmp-style.
 */
static int fw_update_compare_versions(int maj_a, int min_a, int pat_a,
                                      int maj_b, int min_b, int pat_b)
{
    if (maj_a != maj_b)
    {
        return maj_a - maj_b;
    }
    if (min_a != min_b)
    {
        return min_a - min_b;
    }
    return pat_a - pat_b;
}

/**
 * @brief   Scan a candidate file for the FW_VERSION_MARKER_PREFIX marker and
 *          extract the version string that follows it.
 *
 * Reads the file in bounded chunks (never loads the whole file into memory),
 * carrying a small overlap window across chunk boundaries so the marker
 * can never be missed if it straddles one.
 *
 * @return  true if a marker was found and a non-empty version string was
 *          extracted into out_buf.
 */
static bool fw_update_extract_candidate_version(FILE* f, char* out_buf,
                                                size_t out_buf_len)
{
    const char*  prefix     = FW_VERSION_MARKER_PREFIX;
    const size_t prefix_len = strlen(prefix);
    /* Enough trailing context after a match to safely extract a full
     * version string in one pass, without needing data from the next
     * chunk. */
    const size_t safety_len = prefix_len + FW_UPDATE_MAX_VERSION_LEN;

    /* Sized for a full chunk read plus the max carry-forward (safety_len),
     * so `buf + carry_len` can never write past the end of buf. */
    uint8_t buf[FW_UPDATE_CHUNK_SIZE + FW_UPDATE_MAX_VERSION_LEN +
                (sizeof(FW_VERSION_MARKER_PREFIX) - 1)];
    size_t  carry_len   = 0;
    bool    eof_reached = false;

    if (sd_drv_seek(f, 0) != SD_DRV_OK)
    {
        return false;
    }

    while (true)
    {
        size_t bytes_read = 0;

        if (!eof_reached)
        {
            int read_ret =
                sd_drv_read(f, buf + carry_len, FW_UPDATE_CHUNK_SIZE);
            if (read_ret < 0)
            {
                return false;
            }
            bytes_read = (size_t)read_ret;
            if (bytes_read < FW_UPDATE_CHUNK_SIZE)
            {
                eof_reached = true;
            }
        }

        size_t total_len = carry_len + bytes_read;

        if (total_len < prefix_len)
        {
            break;
        }

        size_t search_limit = total_len - prefix_len;

        for (size_t i = 0; i <= search_limit; i++)
        {
            bool have_safety_margin = (i + safety_len <= total_len);

            if (!have_safety_margin && !eof_reached)
            {
                /* Not enough trailing context yet - carry forward from
                 * here and re-scan with more data next iteration. */
                break;
            }

            if (memcmp(buf + i, prefix, prefix_len) == 0)
            {
                size_t version_start = i + prefix_len;
                size_t copy_len      = 0;

                while (version_start + copy_len < total_len &&
                       copy_len < out_buf_len - 1)
                {
                    char c = (char)buf[version_start + copy_len];
                    if (c == '\0')
                    {
                        break;
                    }
                    out_buf[copy_len] = c;
                    copy_len++;
                }

                if (copy_len > 0)
                {
                    out_buf[copy_len] = '\0';
                    return true;
                }

                /* Empty match - e.g. the bare FW_VERSION_MARKER_PREFIX
                 * literal this module itself uses (with nothing after it),
                 * also present somewhere else in this binary. Not a real
                 * marker; keep searching for one that actually has a
                 * version attached. */
            }
        }

        if (eof_reached)
        {
            break;
        }

        /* Carry the unsearched tail forward into the next chunk. */
        size_t carry_start =
            (total_len > safety_len) ? (total_len - safety_len) : 0;
        size_t new_carry_len = total_len - carry_start;

        memmove(buf, buf + carry_start, new_carry_len);
        carry_len = new_carry_len;
    }

    return false;
}

/**
 * @brief   Read the persisted last-attempted-version + its outcome.
 *
 * Retry-loop prevention: paired with fw_update_persist_attempt() and
 * fw_update_confirm_boot_ok() so a candidate that flashes but crashes
 * before reaching CONNECT (rolled back by the bootloader) doesn't get
 * re-flashed and re-crash forever.
 *
 * @return  true if a "last_try" value exists (out_version/out_try_ok are
 *          only meaningful if this returns true).
 */
static bool fw_update_get_last_try(char* out_version, size_t out_version_len,
                                   bool* out_try_ok)
{
    nvs_handle_t handle;

    if (nvs_open(FW_UPDATE_NVS_NAMESPACE, NVS_READONLY, &handle) != ESP_OK)
    {
        return false;
    }

    size_t    len = out_version_len;
    esp_err_t err =
        nvs_get_str(handle, FW_UPDATE_NVS_KEY_LAST_TRY, out_version, &len);

    if (err != ESP_OK)
    {
        nvs_close(handle);
        return false;
    }

    uint8_t try_ok_u8 = 1; /* default true if key missing: nothing pending */
    nvs_get_u8(handle, FW_UPDATE_NVS_KEY_TRY_OK, &try_ok_u8);
    *out_try_ok = (try_ok_u8 != 0);

    nvs_close(handle);
    return true;
}

/**
 * @brief   Persist "we are about to attempt this version, outcome unknown".
 *
 * Write half of the retry-loop-prevention record read by
 * fw_update_get_last_try() - see its doc comment. Must be called before any
 * flash data is written, so a mid-flash power loss still leaves a correct,
 * conservative "treat as blocked" record.
 */
static void fw_update_persist_attempt(const char* version_str)
{
    nvs_handle_t handle;

    if (nvs_open(FW_UPDATE_NVS_NAMESPACE, NVS_READWRITE, &handle) != ESP_OK)
    {
        APP_LOGW("Failed to open NVS to persist update-attempt state.");
        return;
    }

    nvs_set_str(handle, FW_UPDATE_NVS_KEY_LAST_TRY, version_str);
    nvs_set_u8(handle, FW_UPDATE_NVS_KEY_TRY_OK, 0);
    nvs_commit(handle);
    nvs_close(handle);
}

/* ###### Public function implementation ###### */
fw_update_result_t fw_update_check_and_apply(void)
{
    const sd_drv_config_t sd_cfg = SD_DRV_CONFIG;

    /* This module's own dependency on the SD card being mounted - does not
     * rely on audio_playback_init() having run first. sd_drv_open() is
     * idempotent (guards against double-init), so this is a no-op if the
     * card is already mounted. */
    if (sd_drv_open(&sd_cfg) != SD_DRV_OK)
    {
        APP_LOGE("Failed to open SD card driver.");
        return FW_UPDATE_RESULT_DONE;
    }

    struct stat st;

    if (stat(FW_UPDATE_CANDIDATE_PATH, &st) != 0)
    {
        /* No candidate present - the common case on every normal boot. */
        APP_LOGI("No SD-card firmware candidate found at %s.",
                 FW_UPDATE_CANDIDATE_PATH);
        return FW_UPDATE_RESULT_DONE;
    }

    candidate_size = (size_t)st.st_size;

    if (candidate_size < FW_UPDATE_MIN_IMAGE_SIZE)
    {
        APP_LOGW("Ignoring SD candidate: implausibly small (%u bytes).",
                 (unsigned)candidate_size);
        return FW_UPDATE_RESULT_DONE;
    }

    APP_LOGI("SD candidate found (%u bytes), checking version...",
             (unsigned)candidate_size);

    FILE* f;
    if (sd_drv_open_file(FW_UPDATE_CANDIDATE_RELATIVE_PATH, &f) != SD_DRV_OK)
    {
        APP_LOGE("Failed to open candidate firmware file.");
        return FW_UPDATE_RESULT_DONE;
    }

    char candidate_version[FW_UPDATE_MAX_VERSION_LEN] = {0};
    if (!fw_update_extract_candidate_version(f, candidate_version,
                                             sizeof(candidate_version)))
    {
        APP_LOGW("Ignoring SD candidate: no FW_VERSION marker found.");
        sd_drv_close_file(f);
        return FW_UPDATE_RESULT_DONE;
    }

    int cand_major, cand_minor, cand_patch;
    if (!fw_update_parse_clean_version(candidate_version, &cand_major,
                                       &cand_minor, &cand_patch))
    {
        APP_LOGW("Ignoring SD candidate: version '%s' is not a clean release "
                 "tag.",
                 candidate_version);
        sd_drv_close_file(f);
        return FW_UPDATE_RESULT_DONE;
    }

    int  run_major, run_minor, run_patch;
    bool running_is_clean = fw_update_parse_clean_version(
        FW_VERSION_STRING, &run_major, &run_minor, &run_patch);

    bool eligible;
    if (running_is_clean)
    {
        eligible =
            fw_update_compare_versions(cand_major, cand_minor, cand_patch,
                                       run_major, run_minor, run_patch) > 0;
    }
    else
    {
        /* Running firmware is a dev build - never meant to stay on
         * production hardware, so accept any clean release candidate
         * unconditionally. */
        APP_LOGI("Running firmware is a dev build (%s); accepting clean "
                 "candidate %s unconditionally.",
                 FW_VERSION_STRING, candidate_version);
        eligible = true;
    }

    if (!eligible)
    {
        APP_LOGI("SD candidate %s is not newer than running version %s, "
                 "skipping.",
                 candidate_version, FW_VERSION_STRING);
        sd_drv_close_file(f);
        return FW_UPDATE_RESULT_DONE;
    }

    char last_try[FW_UPDATE_MAX_VERSION_LEN] = {0};
    bool last_try_ok                         = true;
    if (fw_update_get_last_try(last_try, sizeof(last_try), &last_try_ok))
    {
        if (last_try_ok == false &&
            strncmp(last_try, candidate_version, sizeof(last_try)) == 0)
        {
            APP_LOGE("Refusing to retry firmware version %s: it previously "
                     "failed its post-update health check and was rolled back. "
                     "Replace the SD card image with a different version, or "
                     "factory-reset, to retry.",
                     candidate_version);
            sd_drv_close_file(f);
            return FW_UPDATE_RESULT_DONE;
        }
    }

    target_partition = esp_ota_get_next_update_partition(NULL);
    if (target_partition == NULL)
    {
        APP_LOGE("No inactive OTA partition available.");
        sd_drv_close_file(f);
        return FW_UPDATE_RESULT_DONE;
    }

    esp_err_t err =
        esp_ota_begin(target_partition, candidate_size, &ota_handle);
    if (err != ESP_OK)
    {
        APP_LOGE("esp_ota_begin failed: %s", esp_err_to_name(err));
        ota_handle = 0;
        sd_drv_close_file(f);
        return FW_UPDATE_RESULT_DONE;
    }

    /* Persist retry-guard BEFORE writing any flash data, so a mid-flash
     * power loss still leaves a correct, conservative "treat as blocked"
     * record. */
    fw_update_persist_attempt(candidate_version);

    if (sd_drv_seek(f, 0) != SD_DRV_OK)
    {
        APP_LOGE("Failed to seek candidate file back to start before "
                 "flashing.");
        esp_ota_abort(ota_handle);
        ota_handle = 0;
        sd_drv_close_file(f);
        return FW_UPDATE_RESULT_DONE;
    }

    candidate_file    = f;
    bytes_written     = 0;
    flash_in_progress = true;

    APP_LOGI("Flashing firmware update %s -> %s (%u bytes)...",
             FW_VERSION_STRING, candidate_version, (unsigned)candidate_size);
    /* fw_update_loop_update() takes over from here. */
    return FW_UPDATE_RESULT_IN_PROGRESS;
}

fw_update_result_t fw_update_loop_update(void)
{
    if (flash_in_progress == false)
    {
        return FW_UPDATE_RESULT_IDLE;
    }

    uint8_t buf[FW_UPDATE_CHUNK_SIZE];
    size_t  to_read = candidate_size - bytes_written;
    if (to_read > sizeof(buf))
    {
        to_read = sizeof(buf);
    }

    int read_ret = sd_drv_read(candidate_file, buf, to_read);
    if (read_ret <= 0)
    {
        fw_update_abort_and_finish(
            "unexpected short read from SD card during flash");
        return FW_UPDATE_RESULT_DONE;
    }
    size_t bytes_read = (size_t)read_ret;

    esp_err_t err = esp_ota_write(ota_handle, buf, bytes_read);
    if (err != ESP_OK)
    {
        char reason[64];
        snprintf(reason, sizeof(reason), "esp_ota_write failed: %s",
                 esp_err_to_name(err));
        fw_update_abort_and_finish(reason);
        return FW_UPDATE_RESULT_DONE;
    }

    bytes_written += bytes_read;

    if (bytes_written < candidate_size)
    {
        return FW_UPDATE_RESULT_IN_PROGRESS; /* more chunks needed on
                                                 subsequent loop() calls */
    }

    /* Full image transferred. */
    sd_drv_close_file(candidate_file);
    candidate_file = NULL;

    err        = esp_ota_end(ota_handle);
    ota_handle = 0;
    if (err != ESP_OK)
    {
        flash_in_progress = false;
        APP_LOGE("esp_ota_end failed (image validation failed): %s",
                 esp_err_to_name(err));
        return FW_UPDATE_RESULT_DONE;
    }

    err = esp_ota_set_boot_partition(target_partition);
    if (err != ESP_OK)
    {
        flash_in_progress = false;
        APP_LOGE("esp_ota_set_boot_partition failed: %s", esp_err_to_name(err));
        return FW_UPDATE_RESULT_DONE;
    }

    APP_LOGI(
        "Firmware update flashed successfully, rebooting into new image...");
    vTaskDelay(pdMS_TO_TICKS(200)); /* let the log line above flush */
    esp_restart();                  /* never returns */
}

void fw_update_confirm_boot_ok(void)
{
    /* Always mark the image we're running right now as good. Do this every
     * time, not just below when the retry-block record matches - that
     * record might be about a different (older) image, not this one. */
    esp_err_t mark_err = esp_ota_mark_app_valid_cancel_rollback();
    if (mark_err != ESP_OK)
    {
        APP_LOGW("esp_ota_mark_app_valid_cancel_rollback failed: %s",
                 esp_err_to_name(mark_err));
    }

    nvs_handle_t handle;

    if (nvs_open(FW_UPDATE_NVS_NAMESPACE, NVS_READWRITE, &handle) != ESP_OK)
    {
        return;
    }

    uint8_t try_ok_u8 = 1;
    nvs_get_u8(handle, FW_UPDATE_NVS_KEY_TRY_OK, &try_ok_u8);

    if (try_ok_u8 == 0)
    {
        char   last_try[FW_UPDATE_MAX_VERSION_LEN] = {0};
        size_t len                                 = sizeof(last_try);
        bool   has_last_try = (nvs_get_str(handle, FW_UPDATE_NVS_KEY_LAST_TRY,
                                           last_try, &len) == ESP_OK);

        /* Only confirm if the pending record actually matches the image
         * running right now. If it doesn't, this is a stale record from an
         * earlier attempt that never became (or no longer is) the running
         * image - leave it in place so it keeps blocking that other
         * version. */
        if (has_last_try &&
            strncmp(last_try, FW_VERSION_STRING, sizeof(last_try)) == 0)
        {
            nvs_set_u8(handle, FW_UPDATE_NVS_KEY_TRY_OK, 1);
            nvs_commit(handle);
            APP_LOGI("Firmware update confirmed healthy.");

            /* Remove the SD card candidate so it's not re-evaluated (and
             * silently skipped) on every future boot. Non-fatal if this
             * fails (e.g. file already gone) - nothing further to do
             * either way. */
            if (remove(FW_UPDATE_CANDIDATE_PATH) == 0)
            {
                APP_LOGI("Removed applied SD card update file.");
            }
        }
        else
        {
            APP_LOGD("Pending update record (%s) doesn't match running "
                     "version %s; leaving retry-block in place.",
                     has_last_try ? last_try : "?", FW_VERSION_STRING);
        }
    }
    else
    {
        APP_LOGD("No pending firmware update to confirm.");
    }

    nvs_close(handle);
}

void fw_update_clear_history(void)
{
    nvs_handle_t handle;

    if (nvs_open(FW_UPDATE_NVS_NAMESPACE, NVS_READWRITE, &handle) != ESP_OK)
    {
        return;
    }

    nvs_erase_key(handle, FW_UPDATE_NVS_KEY_LAST_TRY);
    nvs_erase_key(handle, FW_UPDATE_NVS_KEY_TRY_OK);
    nvs_commit(handle);
    nvs_close(handle);

    APP_LOGI("Cleared firmware-update retry history.");
}
