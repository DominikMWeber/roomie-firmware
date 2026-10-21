<!-- Wortlaut des Autors, nicht umformulieren (nur Rechtschreibung prüfen).
     Format: siehe roomie_assistant/content.py -->

# Konvertiere mit mir Deine Klänge ins richtige Format!

::: lists only=full
## ZIELFORMAT {#target}
- .raw
- PCM
- 16 kHz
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
Audiobearbeitungsprogramm wie beispielsweise *Audacity* umwandeln.
:::

<!-- Frage und Profi-Weg: Entwurf von Claude, bitte prüfen/umformulieren -->
::: ask
## BIST DU EIN PROFI?
- nopro: Ich bin kein Profi
- pro: Ich bin ein Profi

---
Möchtest Du die Klangdateien selbst umwandeln, oder soll ich das für Dich übernehmen?
:::

::: lists when=nopro
## DATEINAMEN {#names}
1. Klang für einen eingehenden Anruf:   **in**
2. Klang für ausgehenden Anruf:         **out**
3. Kurzer Klang nach Hochfahren:        **startup**
4. Kurzer Klang beim Ablehnen:          **reject**
5. Kurzer Klang für "Anstupser":        **notify**
> Die Dateiendung (z. B. *.mp3*) bleibt, wie sie ist: aus *klingel.mp3* wird *in.mp3*.

---
Damit ich Deine Klangdateien den jeweiligen Funktionen zuordnen kann, müssen sie gleich ganz
bestimmte Namen bekommen:
:::

::: task when=nopro
## {#names}
> Die Dateiendung (z. B. *.mp3*) bleibt, wie sie ist: aus *klingel.mp3* wird *in.mp3*.

## VORBEREITUNG
1. Lege Deine 5 Klangdateien im selben Ordner wie diesen Assistenten ab.
2. Benenne sie wie oben beschrieben um.
3. Achte bitte darauf, dass sich außer den 5 Klangdateien und diesem Assistenten keine weiteren Inhalte und Dateien im Ordner befinden.

---
Jetzt bist Du dran: Wenn ich die Umwandlung für Dich erledigen soll, befolge die Schritte
unten!\
Wenn Deine 5 Klangdateien umbenannt in diesem Ordner liegen, wähle ERLEDIGT.
:::

::: run convert when=nopro
:::

::: convert when=ok only=full
Super! Das hat geklappt. Weiter geht's mit dem nächsten Schritt!
:::

<!-- Warnung bei fehlenden Dateien: Entwurf von Claude, bitte prüfen/umformulieren -->
::: convert when=partial only=full
Das hat geklappt, aber nicht alle 5 Klangdateien waren da. Die fehlenden habe ich übersprungen.

Achtung: Dein roomie startet nur, wenn alle 5 Klangdateien auf der SD-Karte liegen. Wenn Du nur
einzelne Klänge austauschen möchtest und die anderen schon auf der SD-Karte sind, ist das in
Ordnung. Sonst geh mit RÜCKTASTE zurück und lege die fehlenden Klangdateien in diesen Ordner.
:::

::: mascot when=ok only=convert finished end
Super! Das hat geklappt. Deine Klangdateien liegen jetzt im .raw-Format in diesem Ordner.

Viel Spaß mit roomie!
:::

::: convert when=partial only=convert finished end
Das hat geklappt, aber nicht alle 5 Klangdateien waren da. Die fehlenden habe ich übersprungen,
die anderen liegen jetzt im .raw-Format in diesem Ordner.

Achtung: Dein roomie startet nur, wenn alle 5 Klangdateien auf der SD-Karte liegen. Wenn Du nur
einzelne Klänge austauschen möchtest und die anderen schon auf der SD-Karte sind, ist das in
Ordnung. Sonst geh mit RÜCKTASTE zurück und lege die fehlenden Klangdateien in diesen Ordner.

Viel Spaß mit roomie!
:::

::: convert when=fail end
Schade! Das hat nicht geklappt. Bitte prüfe nochmal, ob Deine Klangdateien die besprochenen
Voraussetzungen erfüllen, und starte mich dann bitte nochmal neu.
:::

::: task when=pro
## DATEINAMEN {#raw_names}
1. Klang für einen eingehenden Anruf:   **in.raw**
2. Klang für ausgehenden Anruf:         **out.raw**
3. Kurzer Klang nach Hochfahren:        **startup.raw**
4. Kurzer Klang beim Ablehnen:          **reject.raw**
5. Kurzer Klang für "Anstupser":        **notify.raw**

## SO GEHT'S
- Wandle Deine 5 Klangdateien mit einem Audiobearbeitungsprogramm wie *Audacity* ins Zielformat um: .raw, PCM, 16 kHz, signed 16-bit, mono.
- Bearbeite sie so, dass die maximale Lautstärke jeder Klangdatei bei ca. 50%-60% des maximalen Wertebereichs liegt.
- Speichere die fertigen Dateien unter den Namen oben im selben Ordner wie diesen Assistenten.

---
Jetzt bist Du dran: Wandle Deine Klangdateien wie unten beschrieben selbst um!\
Wenn alle 5 Klangdateien im richtigen Format sind, wähle ERLEDIGT.
:::

::: mascot when=pro only=convert finished end
Super! Deine Klangdateien sind jetzt im richtigen Format.

Viel Spaß mit roomie!
:::
