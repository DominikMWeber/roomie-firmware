<!-- Translation of locales/de (the German original is authoritative).
     Format: see roomie_assistant/content.py -->

# Flash the firmware onto your roomie!

::: mascot
In this step I'll put the firmware onto your roomie. You only need this when setting it up for
the very first time: later updates reach your roomie conveniently via the SD card.
:::

::: task only=full,next
## HOW TO
- Insert the SD card with your sounds into your roomie.
- Connect your roomie to this computer with the USB cable.
- Use a cable that carries data: with a charge-only cable I can't find your roomie.
- Close all other programs that are currently connected to your roomie.

---
Now it's your turn: get your roomie ready as described below!\
Once the SD card is in and your roomie is connected, choose DONE.
:::

::: task only=flash
## HOW TO
- Connect your roomie to this computer with the USB cable.
- Use a cable that carries data: with a charge-only cable I can't find your roomie.
- Close all other programs that are currently connected to your roomie.

---
Now it's your turn: connect your roomie as described below!\
Once your roomie is connected, choose DONE.
:::

::: run flash
:::

::: flash when=ok only=flash finished end
Great! The firmware is now on your roomie, and it's restarting.

Have fun with roomie!
:::

::: flash when=ok only=full,next
Great! The firmware is now on your roomie, and it's restarting.
:::

::: mascot when=ok only=full,next finished end
For the rest of the setup, follow the instructions in the comic guide!\
Got another roomie? Then just start me again!

Have fun with roomie! I need to go now! Bye!
:::

::: flash when=fail end
Oh no! That didn't work. You can see the reason below. Check the USB cable and the connection,
then try again with BACKSPACE.
:::
