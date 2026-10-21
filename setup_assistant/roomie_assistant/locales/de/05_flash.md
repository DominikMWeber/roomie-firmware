<!-- PLATZHALTER: Texte von Claude, bis der Autor sie schreibt. Ablauf: Einleitung,
     Aufgabe "anschließen", Flashen, Erfolg oder Fehler.
     Format: siehe roomie_assistant/content.py -->

# Flashe die Firmware auf Deinen roomie!

::: mascot
In diesem Schritt spiele ich gleich die Firmware auf Deinen roomie. Das ist nur beim
allerersten Einrichten nötig: Spätere Updates bekommt Dein roomie ganz bequem über die SD-Karte.
:::

::: task
## SO GEHT'S
- Verbinde Deinen roomie mit dem USB-Kabel mit diesem Computer.
- Nimm ein Kabel, das Daten überträgt: Mit einem reinen Ladekabel finde ich Deinen roomie nicht.
- Schließe alle anderen Programme, die gerade mit Deinem roomie verbunden sind.

---
Jetzt bist Du dran: Schließe Deinen roomie wie unten beschrieben an!\
Wenn Dein roomie angeschlossen ist, wähle ERLEDIGT.
:::

::: run flash
:::

::: flash when=ok finished end
Super! Die Firmware ist jetzt auf Deinem roomie, und er startet gerade neu.

Viel Spaß mit roomie!
:::

::: flash when=fail end
Schade! Das hat nicht geklappt. Den Grund siehst Du unten. Prüfe das USB-Kabel und die
Verbindung, und versuche es dann mit RÜCKTASTE nochmal.
:::
