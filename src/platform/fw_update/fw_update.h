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
 *
 * This module sits below the application layer and knows nothing about the
 * FSM: its public functions report outcome via return status only. The
 * caller (fsm_actions.c / main.cpp) is responsible for dispatching
 * FW_UPDATE_DONE_SIG when a result indicates the update phase has concluded.
 *
 * Runs right after system_init_early() (Serial + logging only), before the
 * rest of system init (system_init_late()) - so an update can rescue a
 * device even if a later peripheral's init is broken. No failure here ever
 * leads to NON_RECOVERABLE_SIG itself: it's always about the optional
 * update attempt, never the running image, so boot just continues on the
 * current firmware.
 */
#ifndef __FW_UPDATE_H__
#define __FW_UPDATE_H__

#ifdef __cplusplus
extern "C"
{
#endif

    /**
     * @brief   Outcome of a fw_update_check_and_apply() /
     *          fw_update_loop_update() call.
     */
    typedef enum
    {
        FW_UPDATE_RESULT_IDLE,        ///< Nothing to do - no dispatch needed.
        FW_UPDATE_RESULT_IN_PROGRESS, ///< Flash in progress - keep calling
                                       ///< fw_update_loop_update().
        FW_UPDATE_RESULT_DONE, ///< Update phase concluded (no candidate,
                                ///< ineligible, or failed) - caller should
                                ///< dispatch FW_UPDATE_DONE_SIG.
    } fw_update_result_t;

    /**
     * @brief   Check the SD card for a candidate firmware image and, if
     *          eligible, begin flashing it.
     *
     * Called once, from fsm_handle_fw_update_entry() on entering
     * FSM_STATE_FW_UPDATE. Performs the fast synchronous checks (candidate
     * presence, version extraction/comparison, retry-block check).
     *
     * @return  FW_UPDATE_RESULT_DONE if no flash is warranted (caller should
     *          dispatch FW_UPDATE_DONE_SIG), or FW_UPDATE_RESULT_IN_PROGRESS
     *          if a flash was armed and fw_update_loop_update() should now
     *          be driven.
     */
    fw_update_result_t fw_update_check_and_apply(void);

    /**
     * @brief   Drive the chunked flash-write process, one bounded step at a
     *          time.
     *
     * Called every iteration of main.cpp's loop() while
     * fsm_get_state() == FSM_STATE_FW_UPDATE.
     *
     * @return  FW_UPDATE_RESULT_IDLE if no flash is in progress,
     *          FW_UPDATE_RESULT_IN_PROGRESS if more chunks remain, or
     *          FW_UPDATE_RESULT_DONE on a recoverable failure (caller should
     *          dispatch FW_UPDATE_DONE_SIG to let boot continue on the
     *          current firmware). On success this reboots directly and never
     *          returns.
     */
    fw_update_result_t fw_update_loop_update(void);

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
