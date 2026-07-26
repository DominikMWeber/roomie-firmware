/** @file fw_update.h
 *
 * @brief SD-card firmware updater.
 *
 * Checks for a candidate firmware image on the SD card at boot, and if it is
 * a genuinely newer release (a clean `vX.Y.Z` tag, not a dev/dirty build),
 * flashes it to the inactive OTA partition and reboots into it. Opens the SD
 * card driver itself (sd_drv_open() is idempotent, so this is a no-op if
 * audio_playback_init() already mounted it) and relies on the board's
 * OTA-capable partition table / bootloader rollback support - see CLAUDE.md
 * for the full design rationale.
 */
#ifndef __FW_UPDATE_H__
#define __FW_UPDATE_H__

#ifdef __cplusplus
extern "C"
{
#endif

    /**
     * @brief   Check the SD card for a candidate firmware image and, if
     *          eligible, begin flashing it.
     *
     * Called once, from fsm_handle_fw_update_entry() on entering
     * FSM_STATE_FW_UPDATE. Performs the fast synchronous checks (candidate
     * presence, version extraction/comparison, retry-block check). If no
     * flash is warranted, dispatches FW_UPDATE_DONE_SIG itself before
     * returning. If a flash is warranted, arms internal state and returns
     * without dispatching anything - fw_update_loop_update() takes over.
     *
     * @return  void
     */
    void fw_update_check_and_apply(void);

    /**
     * @brief   Drive the chunked flash-write process, one bounded step at a
     *          time.
     *
     * Called every iteration of main.cpp's loop() while
     * fsm_get_state() == FSM_STATE_FW_UPDATE. No-op if no flash is in
     * progress. On completion: reboots directly (never returns) on success,
     * or dispatches FW_UPDATE_DONE_SIG on a recoverable failure to let boot
     * continue on the current firmware.
     *
     * @return  void
     */
    void fw_update_loop_update(void);

    /**
     * @brief   Confirm the running image is healthy, cancelling any pending
     *          bootloader rollback.
     *
     * Called from fsm_handle_connect_to_ready() once FSM_STATE_READY is
     * reached for the first time after a boot. No-op if already confirmed
     * for the current running partition.
     *
     * @return  void
     */
    void fw_update_confirm_boot_ok(void);

    /**
     * @brief   Clear any persisted update-retry state.
     *
     * Called from system_factory_reset(). Gives a full factory reset a
     * clean slate to retry a previously-blocked candidate version.
     *
     * @return  void
     */
    void fw_update_clear_history(void);

#ifdef __cplusplus
}
#endif

#endif /* __FW_UPDATE_H__ */
