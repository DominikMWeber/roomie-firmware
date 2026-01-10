/** @file audio_playback.h
 *
 * @brief SD-card audio playback helper.
 *
 * Provides simple APIs to initialize SD-card backed tone files and
 * play fixed-size PCM frames to the speaker via `audio_io`.
 * Incoming and outgoing tones are handled separately and looped
 * automatically on end-of-file.
 */
#ifndef __AUDIO_PLAYBACK_H__
#define __AUDIO_PLAYBACK_H__

#ifdef __cplusplus
extern "C"
{
#endif

#include <stdbool.h>

/* ###### Global defines and switches ###### */
#define AUDIO_PLAYBACK_OK 0
#define AUDIO_PLAYBACK_ERROR -1

    /**
     * @brief Available tone sources on SD-card.
     */
    typedef enum
    {
        /** Incoming call/ring tone ("/in.raw"). */
        AUDIO_PLAYBACK_INCOMING,
        /** Outgoing call/ring tone ("/out.raw"). */
        AUDIO_PLAYBACK_OUTGOING
    } audio_playback_tone_t;

    /**
     * @brief Initialize SD-card playback for incoming/outgoing tones.
     *
     * Opens the SD driver and the tone files. On failure, returns an error
     * and playback APIs will be no-ops until successfully initialized.
     *
     * @return AUDIO_PLAYBACK_OK on success, AUDIO_PLAYBACK_ERROR on failure.
     */
    int audio_playback_init();

    /**
     * @brief Reset both tone file positions to the beginning.
     */
    void audio_playback_reset_files();

    /**
     * @brief Play one audio frame for the selected tone to the speaker.
     *
     * Reads exactly `AUDIO_IO_FRAME_SAMPLES` samples from the selected SD file.
     * On partial read or EOF, repeats the last valid frame to avoid artifacts.
     *
     * @param tone Selected tone source (incoming/outgoing).
     * @return AUDIO_PLAYBACK_OK on success, AUDIO_PLAYBACK_ERROR on failure.
     */
    int audio_playback_play(audio_playback_tone_t tone);

#ifdef __cplusplus
}
#endif

#endif /* __AUDIO_PLAYBACK_H__ */
