<!-- Wortlaut des Autors, nicht umformulieren (nur Rechtschreibung prüfen).
     Format: siehe roomie_assistant/content.py -->

# Konvertiere mit mir Deine Klänge ins richtige Format!

::: lists
## ZIELFORMAT
- .raw
- PCM
- signed 16-bit
- mono

---
Du hast beide SD-Karten erfolgreich formatiert, gut gemacht! Jetzt wird es noch ein bisschen
technischer: Deine Klangdateien kann roomie leider noch nicht lesen, roomie benötigt die
Klangdateien nämlich im folgenden Format:
:::

::: mascot
Aber keine Angst: Du brauchst die Klangdateien nicht selbst in *dieses* Format konvertieren -
die Umwandlung mache ich jetzt für Dich.

Falls Du aber ein Profi bist, verwende gerne ein Audiobearbeitungsprogramm wie beispielsweise
*Audacity* und wandle die Klangdateien selbst um. Bearbeite die Audiodateien so, dass sich die
maximale Lautstärke jeder Klangdatei bei ca. 50%-60% des maximalen Wertebereichs befindet.
:::

::: lists
## VORBEREITUNG
1. Lege Deine 5 Klangdateien im selben Ordner wie diesen Assistenten ab. Der Dateiname der einzelnen Dateien ist erst mal egal.
2. Achte bitte darauf, dass sich außer den 5 Klangdateien und diesem Assistenten keine weiteren Inhalte und Dateien im Ordner befinden.

---
Wenn ich die Umwandlung für Dich erledigen soll, befolge die nachfolgenden Schritte:

Drücke ENTER, sobald Deine 5 Klangdateien in diesem Ordner liegen.
:::

::: run convert
:::

::: convert when=ok
Super! Das hat geklappt. Drücke ENTER, um mit dem letzten Schritt fortzufahren.
:::

::: convert when=fail end
Schade! Das hat nicht geklappt. Bitte prüfe nochmal, ob Deine Klangdateien die besprochenen
Voraussetzungen erfüllen. Drücke ENTER, um mich zu beenden. Starte mich dann bitte nochmal neu.
:::
