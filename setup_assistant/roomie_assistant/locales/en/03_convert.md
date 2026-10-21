<!-- Translation of locales/de (the German original is authoritative).
     Format: see roomie_assistant/content.py -->

# Convert your sounds to the right format with me!

::: lists only=full
## TARGET FORMAT {#target}
- .raw
- PCM
- 16 kHz
- signed 16-bit
- mono

---
You've successfully formatted both SD cards, well done! Now it gets a little more technical:
roomie can't read your sound files just yet, because roomie needs them in the following format:
:::

::: lists only=convert
## {#target}
---
roomie can't read your sound files just yet, because roomie needs them in the following format:
:::

::: mascot
But don't worry: you don't have to convert the sound files to *this* format yourself - I'll do
the conversion for you now.

If you're a pro, though, you can also convert the sound files yourself with an audio editor
such as *Audacity*.
:::

::: ask
## ARE YOU A PRO?
- nopro: I'm not a pro
- pro: I'm a pro

---
Would you like to convert the sound files yourself, or shall I do it for you?
:::

::: lists when=nopro
## FILE NAMES {#names}
1. Sound for an incoming call:  **in**
2. Sound for an outgoing call:  **out**
3. Short sound after start-up:  **startup**
4. Short sound when declining:  **reject**
5. Short sound for a "nudge":   **notify**
> Keep the file extension (e.g. *.mp3*) as it is: *ringing.mp3* becomes *in.mp3*.

---
So that I can match your sound files to their functions, they'll need very specific names:
:::

::: task when=nopro
## {#names}
> Keep the file extension (e.g. *.mp3*) as it is: *ringing.mp3* becomes *in.mp3*.

## PREPARATION
1. Put your 5 sound files in the same folder as this assistant.
2. Rename them as described above.
3. Please make sure that the folder contains nothing except the 5 sound files and this assistant.

---
Now it's your turn: if you'd like me to do the conversion for you, follow the steps below!\
Once your 5 renamed sound files are in this folder, choose DONE.
:::

::: run convert when=nopro
:::

::: convert when=ok only=full
Great! That worked. On to the last step!
:::

::: convert when=partial only=full
That worked, but not all 5 sound files were there. I skipped the missing ones.

Careful: your roomie only starts if all 5 sound files are on the SD card. If you only want to
replace single sounds and the others are already on the SD card, that's fine. Otherwise, go back
with BACKSPACE and put the missing sound files in this folder.
:::

::: mascot when=ok only=convert finished end
Great! That worked. Your sound files are now in this folder in .raw format.

Have fun with roomie!
:::

::: convert when=partial only=convert finished end
That worked, but not all 5 sound files were there. I skipped the missing ones; the others are
now in this folder in .raw format.

Careful: your roomie only starts if all 5 sound files are on the SD card. If you only want to
replace single sounds and the others are already on the SD card, that's fine. Otherwise, go back
with BACKSPACE and put the missing sound files in this folder.

Have fun with roomie!
:::

::: convert when=fail end
Oh no! That didn't work. Please check again whether your sound files meet the requirements we
talked about, and then please start me again.
:::

::: task when=pro
## FILE NAMES {#raw_names}
1. Sound for an incoming call:  **in.raw**
2. Sound for an outgoing call:  **out.raw**
3. Short sound after start-up:  **startup.raw**
4. Short sound when declining:  **reject.raw**
5. Short sound for a "nudge":   **notify.raw**

## HOW TO
- Convert your 5 sound files to the target format with an audio editor such as *Audacity*: .raw, PCM, 16 kHz, signed 16-bit, mono.
- Edit them so that the peak volume of each sound file is at about 50%-60% of the maximum range.
- Save the finished files under the names above in the same folder as this assistant.

---
Now it's your turn: convert your sound files yourself as described below!\
Once all 5 sound files are in the right format, choose DONE.
:::

::: mascot when=pro only=convert finished end
Great! Your sound files are now in the right format.

Have fun with roomie!
:::
