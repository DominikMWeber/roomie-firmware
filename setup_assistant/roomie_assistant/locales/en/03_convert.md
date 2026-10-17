<!-- Translation of locales/de (the German original is authoritative).
     Format: see roomie_assistant/content.py -->

# Convert your sounds to the right format with me!

::: lists
## TARGET FORMAT
- .raw
- PCM
- signed 16-bit
- mono

---
You've successfully formatted both SD cards, well done! Now it gets a little more technical:
roomie can't read your sound files just yet, because roomie needs them in the following format:
:::

::: mascot
But don't worry: you don't have to convert the sound files to *this* format yourself - I'll do
the conversion for you now.

If you're a pro, though, you can also convert the sound files yourself with an audio editor
such as *Audacity*. In that case, edit them so that the peak volume of each sound file is at
about 50%-60% of the maximum range.
:::

::: task
## PREPARATION
1. Put your 5 sound files in the same folder as this assistant. The file names don't matter for now.
2. Please make sure that the folder contains nothing except the 5 sound files and this assistant.

---
If you'd like me to do the conversion for you, follow these steps:\
Are your 5 sound files in this folder?\
Then press ENTER to continue with the conversion.
:::

::: run convert
:::

::: convert when=ok
Great! That worked. Press ENTER to continue with the last step.
:::

::: convert when=fail end
Oh no! That didn't work. Please check again whether your sound files meet the requirements we
talked about. Press ENTER to close me. Then please start me again.
:::
