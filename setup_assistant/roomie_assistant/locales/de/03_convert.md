<!-- Wortlaut des Autors, nicht umformulieren (nur Rechtschreibung prüfen).
     Format: siehe roomie_assistant/content.py -->

# Konvertiere mit mir Deine Klänge ins richtige Format!

::: lists only=full
## ZIELFORMAT {#target}
- .raw
- PCM
- signed 16-bit
- mono

---
Du hast beide SD-Karten erfolgreich formatiert, gut gemacht! Jetzt wird es noch ein bisschen
technischer: Deine Klangdateien kann roomie leider noch nicht lesen, roomie benötigt die
Klangdateien nämlich im folgenden Format:
:::

::: lists only=convert
## {#target}
---
Deine Klangdateien kann roomie leider noch nicht lesen, roomie benötigt die Klangdateien nämlich
im folgenden Format:
:::

::: mascot
Aber keine Angst: Du brauchst die Klangdateien nicht selbst in *dieses* Format konvertieren -
die Umwandlung mache ich jetzt für Dich.

Falls Du aber ein Profi bist, kannst Du die Klangdateien auch selbst mit einem
Audiobearbeitungsprogramm wie beispielsweise *Audacity* umwandeln. Dann solltest Du sie so
bearbeiten, dass sich die maximale Lautstärke jeder Klangdatei bei ca. 50%-60% des maximalen
Wertebereichs befindet.
:::

<!-- Frage und Profi-Weg: Entwurf von Claude, bitte prüfen/umformulieren -->
::: ask
## BIST DU EIN PROFI?
- nopro: Ich bin kein Profi
- pro: Ich bin ein Profi

---
Möchtest Du die Klangdateien selbst umwandeln, oder soll ich das für Dich übernehmen?
:::

::: task when=nopro
## VORBEREITUNG
1. Lege Deine 5 Klangdateien im selben Ordner wie diesen Assistenten ab. Der Dateiname der einzelnen Dateien ist erst mal egal.
2. Achte bitte darauf, dass sich außer den 5 Klangdateien und diesem Assistenten keine weiteren Inhalte und Dateien im Ordner befinden.

---
Jetzt bist Du dran: Wenn ich die Umwandlung für Dich erledigen soll, befolge die Schritte
unten!\
Wenn Deine 5 Klangdateien in diesem Ordner liegen, wähle ERLEDIGT.
:::

::: run convert when=nopro
:::

::: convert when=ok only=full
Super! Das hat geklappt. Weiter geht's mit dem letzten Schritt!
:::

::: mascot when=ok only=convert finished end
Super! Das hat geklappt. Deine Klangdateien liegen jetzt im .raw-Format in diesem Ordner.

Viel Spaß mit roomie!
:::

::: convert when=fail end
Schade! Das hat nicht geklappt. Bitte prüfe nochmal, ob Deine Klangdateien die besprochenen
Voraussetzungen erfüllen, und starte mich dann bitte nochmal neu.
:::

::: task when=pro
## {#target}

## SO GEHT'S
- Wandle Deine 5 Klangdateien mit einem Audiobearbeitungsprogramm wie *Audacity* ins Zielformat oben um, mit einer Abtastrate von 16 kHz.
- Bearbeite sie so, dass die maximale Lautstärke jeder Klangdatei bei ca. 50%-60% des maximalen Wertebereichs liegt.
- Speichere die fertigen .raw-Dateien im selben Ordner wie diesen Assistenten.

---
Jetzt bist Du dran: Wandle Deine Klangdateien wie unten beschrieben selbst um!\
Wenn alle 5 Klangdateien im richtigen Format sind, wähle ERLEDIGT.
:::

::: mascot when=pro only=convert finished end
Super! Deine Klangdateien sind jetzt im richtigen Format.

Viel Spaß mit roomie!
:::
