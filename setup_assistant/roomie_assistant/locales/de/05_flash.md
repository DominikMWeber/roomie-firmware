<!-- PLATZHALTER: Texte von Claude, bis der Autor sie schreibt. Ablauf: Einleitung,
     Aufgabe "anschließen", Flashen, Erfolg oder Fehler.
     Format: siehe roomie_assistant/content.py -->

# Flashe die Firmware auf Deinen roomie!

::: mascot
In diesem Schritt spiele ich gleich die Firmware auf Deinen roomie. Das ist nur beim
allerersten Einrichten nötig: Spätere Updates bekommt Dein roomie ganz bequem über die SD-Karte.
:::

<!-- Kompletter Ablauf: zuerst die SD-Karte einstecken, damit der roomie nach dem Flashen
     gleich mit seinen Klängen startet (sonst startet er ohne Klangdateien in den Fehlerzustand) -->
::: task only=full,next
## SO GEHT'S
- Stecke die SD-Karte mit Deinen Klängen in Deinen roomie.
- Verbinde Deinen roomie mit dem USB-Kabel mit diesem Computer.
- Nimm ein Kabel, das Daten überträgt: Mit einem reinen Ladekabel finde ich Deinen roomie nicht.
- Schließe alle anderen Programme, die gerade mit Deinem roomie verbunden sind.

---
Jetzt bist Du dran: Bereite Deinen roomie wie unten beschrieben vor!\
Wenn die SD-Karte steckt und Dein roomie angeschlossen ist, wähle ERLEDIGT.
:::

::: task only=flash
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

::: flash when=ok only=flash finished end
Super! Die Firmware ist jetzt auf Deinem roomie, und er startet gerade neu.

Viel Spaß mit roomie!
:::

::: flash when=ok only=full,next
Super! Die Firmware ist jetzt auf Deinem roomie, und er startet gerade neu.
:::

<!-- Abschluss des kompletten Ablaufs: Wortlaut des Autors (war das Ende von Schritt 4); "Stecke
     die beiden SD-Karten in Deine beiden roomies." entfällt, die Karte steckt schon -->
::: mascot when=ok only=full,next finished end
Folge für die weitere Inbetriebnahme den Anweisungen der Comic-Anleitung!\
Hast Du noch einen roomie? Dann starte mich einfach nochmal!

Viel Spaß mit roomie! Ich bin dann weg! Ciao!
:::

::: flash when=fail end
Schade! Das hat nicht geklappt. Den Grund siehst Du unten. Prüfe das USB-Kabel und die
Verbindung, und versuche es dann mit RÜCKTASTE nochmal.
:::
