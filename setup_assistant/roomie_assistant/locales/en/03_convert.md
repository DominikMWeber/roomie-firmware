<!-- Translation of locales/de (the German original is authoritative).
     Format: see roomie_assistant/content.py -->

# Convert your sounds to the right format with me!

::: lists only=full
## TARGET FORMAT {#target}
- .raw
- PCM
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
such as *Audacity*. In that case, edit them so that the peak volume of each sound file is at
about 50%-60% of the maximum range.
:::

::: ask
## ARE YOU A PRO?
- nopro: I'm not a pro
- pro: I'm a pro

---
Would you like to convert the sound files yourself, or shall I do it for you?
:::

::: task when=nopro
## PREPARATION
1. Put your 5 sound files in the same folder as this assistant. The file names don't matter for now.
2. Please make sure that the folder contains nothing except the 5 sound files and this assistant.

---
Now it's your turn: if you'd like me to do the conversion for you, follow the steps below!\
Once your 5 sound files are in this folder, choose DONE.
:::

::: run convert when=nopro
:::

::: convert when=ok only=full
Great! That worked. On to the last step!
:::

::: mascot when=ok only=convert finished end
Great! That worked. Your sound files are now in this folder in .raw format.

Have fun with roomie!
:::

::: convert when=fail end
Oh no! That didn't work. Please check again whether your sound files meet the requirements we
talked about, and then please start me again.
:::

::: task when=pro
## {#target}

## HOW TO
- Convert your 5 sound files to the target format above with an audio editor such as *Audacity*, at a sample rate of 16 kHz.
- Edit them so that the peak volume of each sound file is at about 50%-60% of the maximum range.
- Save the finished .raw files in the same folder as this assistant.

---
Now it's your turn: convert your sound files yourself as described below!\
Once all 5 sound files are in the right format, choose DONE.
:::

::: mascot when=pro only=convert finished end
Great! Your sound files are now in the right format.

Have fun with roomie!
:::
